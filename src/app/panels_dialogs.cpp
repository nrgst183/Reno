// Project Properties, the plug-in scan dialog and About.
#include "panels_internal.h"
#include "dialoglook.h"
#include "vprefs.h"
#include "audiotools.h"
#include "../engine/colormgmt.h"
#include "../engine/captions.h"
#include "previewextras.h"
#include "../engine/timefmt.h"
#include "../engine/fxnames.h"
#include "logo.h"
#include "fxlibrary.h"
#include "fxthumbs.h"
#include "playback.h"
#include "timeline.h"
#include "../media/media.h"
#include "lazyrefresh.h"
#include "strconv.h"
#include <QAbstractButton>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QWheelEvent>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QElapsedTimer>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFormLayout>
#include <QGridLayout>
#include <QGuiApplication>
#include <QClipboard>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QListWidget>
#include <QInputDialog>
#include <QDesktopServices>
#include <QProcess>
#include <QTabWidget>
#include <QTabBar>
#include <QThread>
#include <QScreen>
#include <QSysInfo>
#include <QPlainTextEdit>
#include <QLocale>
#include <QStyle>
#include <QTreeWidgetItemIterator>
#include <QDateTime>
#include <QContextMenuEvent>
#include <QCursor>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QPainter>
#include <QPainterPath>
#include <QProgressBar>
#include <QProgressDialog>
#include <QPushButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QScrollBar>
#include <QSpinBox>
#include <QStandardItemModel>
#include <QDir>
#include <QStackedWidget>
#include <QTextBrowser>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <QTreeView>
#include <QListView>
#include <QDrag>
#include <QActionGroup>
#include <QSplitter>
#include <QFileSystemModel>
#include <QUrl>
#include <QVBoxLayout>

namespace reno {
namespace app {

namespace {

struct RateChoice {
    const char* label;
    int num, den;
};
const RateChoice kRates[] = {{"23.976 fps (film, NTSC)", 24000, 1001}, {"24 fps (film)", 24, 1},
                             {"25 fps (PAL)", 25, 1},                  {"29.97 fps (NTSC)", 30000, 1001},
                             {"30 fps", 30, 1},                        {"50 fps", 50, 1},
                             {"59.94 fps", 60000, 1001},               {"60 fps", 60, 1}};
const int kRateCount = (int)(sizeof(kRates) / sizeof(kRates[0]));

struct SizeTemplate {
    const char* label;
    int w, h;
};
const SizeTemplate kTemplates[] = {{"1920 x 1080 (HD)", 1920, 1080},          {"1280 x 720 (HD ready)", 1280, 720},
                                   {"3840 x 2160 (4K UHD)", 3840, 2160},      {"1080 x 1920 (vertical)", 1080, 1920},
                                   {"640 x 480 (standard definition)", 640, 480}};
const int kTemplateCount = (int)(sizeof(kTemplates) / sizeof(kTemplates[0]));

class PropertiesDialog : public QDialog {
public:
    explicit PropertiesDialog(QWidget* parent) : QDialog(parent)
    {
        setObjectName("propertiesDialog");
        setWindowTitle("Project Properties");
        const ProjectSettings& s = AppState::get().project().settings;
        auto* root = new QVBoxLayout(this);
        auto* form = new QFormLayout();

        template_ = new QComboBox(this);
        template_->setObjectName("template");
        template_->addItem("Custom");
        for (const auto& t : kTemplates) template_->addItem(t.label);
        form->addRow("Template:", template_);

        auto* sizeRow = new QHBoxLayout();
        width_ = new QSpinBox(this);
        width_->setObjectName("width");
        width_->setRange(16, 8192);
        width_->setSingleStep(2);
        width_->setSuffix(" px");
        width_->setValue(s.width);
        height_ = new QSpinBox(this);
        height_->setObjectName("height");
        height_->setRange(16, 8192);
        height_->setSingleStep(2);
        height_->setSuffix(" px");
        height_->setValue(s.height);
        sizeRow->addWidget(width_);
        sizeRow->addWidget(new QLabel("x", this));
        sizeRow->addWidget(height_);
        sizeRow->addStretch(1);
        form->addRow("Size:", sizeRow);

        rate_ = new QComboBox(this);
        rate_->setObjectName("frameRate");
        for (const auto& r : kRates) rate_->addItem(r.label);
        rate_->addItem("Custom...");
        form->addRow("Frame rate:", rate_);
        auto* fracRow = new QHBoxLayout();
        num_ = new QSpinBox(this);
        num_->setObjectName("fpsNum");
        num_->setRange(1, 1000000);
        den_ = new QSpinBox(this);
        den_->setObjectName("fpsDen");
        den_->setRange(1, 1000000);
        fracRow->addWidget(num_);
        fracRow->addWidget(new QLabel("/", this));
        fracRow->addWidget(den_);
        fracRow->addWidget(new QLabel("frames per second", this));
        fracRow->addStretch(1);
        form->addRow("Custom rate:", fracRow);

        sampleRate_ = new QComboBox(this);
        sampleRate_->setObjectName("sampleRate");
        for (int hz : {44100, 48000, 96000}) sampleRate_->addItem(QString("%1 Hz").arg(hz), hz);
        int sr = sampleRate_->findData(s.sampleRate);
        if (sr < 0) {
            sampleRate_->addItem(QString("%1 Hz").arg(s.sampleRate), s.sampleRate);
            sr = sampleRate_->count() - 1;
        }
        sampleRate_->setCurrentIndex(sr);
        form->addRow("Sample rate:", sampleRate_);
        root->addLayout(form);

        auto* note = new QLabel("Effects already on the timeline keep the picture size they were made at until the project is reopened. "
                                "Sizes are made even, as video formats need.",
                                this);
        note->setObjectName("note");
        note->setWordWrap(true);
        note->setPalette([note] {
            QPalette p = note->palette();
            p.setColor(QPalette::WindowText, QColor(170, 170, 175));
            return p;
        }());
        root->addWidget(note);

        auto* row = new QHBoxLayout();
        row->addStretch(1);
        auto* ok = new QPushButton("OK", this);
        ok->setObjectName("ok");
        ok->setDefault(true);
        auto* cancel = new QPushButton("Cancel", this);
        cancel->setObjectName("cancel");
        row->addWidget(ok);
        row->addWidget(cancel);
        root->addLayout(row);

        int ri = kRateCount;
        for (int k = 0; k < kRateCount; ++k)
            if ((long long)kRates[k].num * s.fpsDen == (long long)s.fpsNum * kRates[k].den) ri = k;
        rate_->setCurrentIndex(ri);
        num_->setValue(s.fpsNum);
        den_->setValue(s.fpsDen);
        syncRate();
        syncTemplate();

        QObject::connect(template_, &QComboBox::activated, [this](int index) {
            if (index <= 0) return;
            width_->setValue(kTemplates[index - 1].w);
            height_->setValue(kTemplates[index - 1].h);
        });
        QObject::connect(width_, &QSpinBox::valueChanged, [this](int) { syncTemplate(); });
        QObject::connect(height_, &QSpinBox::valueChanged, [this](int) { syncTemplate(); });
        QObject::connect(rate_, &QComboBox::currentIndexChanged, [this](int) { syncRate(); });
        QObject::connect(ok, &QPushButton::clicked, [this] { apply(); accept(); });
        QObject::connect(cancel, &QPushButton::clicked, [this] { reject(); });
    }

private:
    void syncTemplate()
    {
        int found = 0;
        for (int k = 0; k < kTemplateCount; ++k)
            if (kTemplates[k].w == width_->value() && kTemplates[k].h == height_->value()) found = k + 1;
        QSignalBlocker b(template_);
        template_->setCurrentIndex(found);
    }

    void syncRate()
    {
        const int i = rate_->currentIndex();
        const bool custom = i >= kRateCount;
        if (!custom) {
            num_->setValue(kRates[i].num);
            den_->setValue(kRates[i].den);
        }
        num_->setEnabled(custom);
        den_->setEnabled(custom);
    }

    void apply()
    {
        const int w = width_->value() & ~1, h = height_->value() & ~1;
        const int num = num_->value(), den = den_->value();
        const int hz = sampleRate_->currentData().toInt();
        const ProjectSettings& cur = AppState::get().project().settings;
        if (cur.width == w && cur.height == h && cur.fpsNum == num && cur.fpsDen == den && cur.sampleRate == hz) return;
        AppState::get().edit("Project Properties", [=](Project& p) {
            p.settings.width = w;
            p.settings.height = h;
            p.settings.fpsNum = num;
            p.settings.fpsDen = den;
            p.settings.sampleRate = hz;
        });
    }

    QComboBox *template_ = nullptr, *rate_ = nullptr, *sampleRate_ = nullptr;
    QSpinBox *width_ = nullptr, *height_ = nullptr, *num_ = nullptr, *den_ = nullptr;
};

}  // namespace

void runProjectProperties(QWidget* parent)
{
    PropertiesDialog dlg(parent);
    dlg.exec();
}

namespace {

// The scan itself is ScanTask's (catalog.h), one at a time on its own thread; the dialog polls it on a timer.
// If one is already running (the splash screen's, sent to the background with Skip) the dialog shows that one.
class ScanDialog : public QDialog {
public:
    ScanDialog(QWidget* parent, bool full, const std::string& exe) : QDialog(parent)
    {
        setObjectName("scanDialog");
        setWindowTitle("Looking for Plug-Ins");
        setMinimumWidth(460);
        auto* root = new QVBoxLayout(this);
        const bool joined = !ScanTask::get().start(exe, full, false);
        title_ = new QLabel(full && !joined ? "Trying every plug-in again..." : "Looking for new plug-ins...", this);
        title_->setObjectName("scanTitle");
        QFont f = title_->font();
        f.setBold(true);
        title_->setFont(f);
        what_ = new QLabel("Starting...", this);
        what_->setObjectName("scanWhat");
        what_->setTextFormat(Qt::PlainText);
        what_->setWordWrap(false);
        bar_ = new QProgressBar(this);
        bar_->setObjectName("scanBar");
        bar_->setRange(0, 0);  // busy until the file count is known
        count_ = new QLabel(this);
        count_->setObjectName("scanCount");
        summary_ = new QLabel(this);
        summary_->setObjectName("scanSummary");
        summary_->setWordWrap(true);
        root->addWidget(title_);
        root->addWidget(what_);
        root->addWidget(bar_);
        root->addWidget(count_);
        root->addWidget(summary_);
        auto* row = new QHBoxLayout();
        background_ = new QPushButton("Run in &Background", this);
        background_->setObjectName("scanBackground");
        background_->setToolTip("Close this window and go on working: the status bar shows the search, and the lists are "
                                "brought up to date when it is done");
        row->addWidget(background_);
        row->addStretch(1);
        cancel_ = new QPushButton("Cancel", this);
        cancel_->setObjectName("scanCancel");
        close_ = new QPushButton("Close", this);
        close_->setObjectName("scanClose");
        close_->hide();
        row->addWidget(cancel_);
        row->addWidget(close_);
        root->addLayout(row);

        QObject::connect(cancel_, &QPushButton::clicked, [this] {
            ScanTask::get().cancel();
            cancel_->setEnabled(false);
            background_->setEnabled(false);
            what_->setText("Stopping...");
        });
        QObject::connect(close_, &QPushButton::clicked, [this] { accept(); });
        QObject::connect(background_, &QPushButton::clicked, [this] {
            inBackground_ = true;
            if (QWidget* w = parentWidget() ? parentWidget()->window() : nullptr) watchBackgroundScan(w);
            accept();
        });
        serial_ = ScanTask::get().state().serial;
        poll_ = new QTimer(this);
        poll_->setInterval(40);
        QObject::connect(poll_, &QTimer::timeout, [this] {
            const ScanTask::State st = ScanTask::get().state();
            if (st.serial != serial_ || !st.running) {
                poll_->stop();
                ScanTask::get().join();
                finished(st.serial == serial_ ? st.failure : std::string(), st.cancelled);
                return;
            }
            progress(st.what, st.done, st.total);
        });
        poll_->start();
    }

    ~ScanDialog() override { stop(); }
    void reject() override
    {
        stop();
        QDialog::reject();
    }

    void progress(const std::string& what, int done, int total)
    {
        if (finished_) return;
        if (total > 0) {
            bar_->setRange(0, total);
            bar_->setValue(done);
            count_->setText(QString("%1 of %2 done").arg(done).arg(total));
        }
        if (!what.empty() && cancel_->isEnabled()) what_->setText(QString("Trying %1").arg(qs(what)));
    }

    void finished(const std::string& failure, bool cancelled)
    {
        finished_ = true;
        AppState::get().notify(kCatalog);
        int vTotal = 0, vBad = 0, aTotal = 0, aBad = 0;
        for (const auto& e : Catalog::get().video()) { ++vTotal; if (!e.ok) ++vBad; }
        for (const auto& e : Catalog::get().audio()) { ++aTotal; if (!e.ok) ++aBad; }
        title_->setText(!failure.empty() ? "Looking for plug-ins failed" : cancelled ? "Stopped" : "Finished");
        what_->setText("");
        if (bar_->maximum() == 0) bar_->setRange(0, 1);
        if (!cancelled && failure.empty()) bar_->setValue(bar_->maximum());
        count_->setText("");
        QString text;
        if (!failure.empty()) text = QString("The search stopped because of an error: %1\n\n").arg(qs(failure));
        else if (cancelled) text = "The search was stopped; plug-ins not reached yet keep what was known about them.\n\n";
        text += QString("%1 video %2 found, %3.\n%4 audio %5 found, %6.")
                    .arg(vTotal).arg(vTotal == 1 ? "effect" : "effects").arg(vBad == 0 ? QString("all work") : QString("%1 do not work").arg(vBad))
                    .arg(aTotal).arg(aTotal == 1 ? "effect" : "effects").arg(aBad == 0 ? QString("all work") : QString("%1 do not work").arg(aBad));
        if (vBad + aBad > 0) text += "\nPoint at a grayed entry in the lists to see why.";
        summary_->setText(text);
        cancel_->hide();
        background_->hide();
        close_->show();
        close_->setDefault(true);
    }

private:
    // closed early (Esc, window X): stop the scan like Cancel, unless it was sent to the background
    void stop()
    {
        if (finished_ || inBackground_) return;
        poll_->stop();
        if (ScanTask::get().state().serial == serial_) {
            ScanTask::get().cancel();
            ScanTask::get().join();
            AppState::get().notify(kCatalog);
        }
        finished_ = true;
    }
    QLabel *title_ = nullptr, *what_ = nullptr, *count_ = nullptr, *summary_ = nullptr;
    QProgressBar* bar_ = nullptr;
    QPushButton *cancel_ = nullptr, *close_ = nullptr, *background_ = nullptr;
    QTimer* poll_ = nullptr;
    int serial_ = 0;
    bool finished_ = false, inBackground_ = false;
};

}  // namespace

void watchBackgroundScan(QWidget* owner)
{
    auto* timer = new QTimer(owner);
    timer->setObjectName("backgroundScanWatch");
    timer->setInterval(250);
    const int serial = ScanTask::get().state().serial;
    QObject::connect(timer, &QTimer::timeout, timer, [timer, serial] {
        const ScanTask::State s = ScanTask::get().state();
        if (s.serial != serial || !s.running) {
            timer->stop();
            timer->deleteLater();
            if (!ScanTask::get().state().running) ScanTask::get().join();
            AppState::get().notify(kCatalog);
            if (s.serial == serial)
                AppState::get().status(!s.failure.empty() ? "Looking for plug-ins stopped: " + s.failure
                                       : s.cancelled          ? std::string("Looking for plug-ins was stopped")
                                                              : std::string("Finished looking for new plug-ins"));
            return;
        }
        if (s.total > 0)
            AppState::get().status(strfmt("Looking for new plug-ins in the background: %d of %d%s%s", s.done, s.total,
                                          s.what.empty() ? "" : " - ", s.what.c_str()));
    });
    timer->start();
}

void runPluginScan(QWidget* parent, bool full)
{
    const std::string exe = defaultProbeExe();
    if (!fileExists(exe)) {
        QMessageBox box(QMessageBox::Warning, "Looking for Plug-Ins",
                        QString("Plug-ins cannot be looked for because the helper program is missing.\n\nExpected file:\n%1\n\n"
                                "It is installed next to Reno; reinstalling Reno puts it back.")
                            .arg(QDir::toNativeSeparators(qs(exe))),
                        QMessageBox::Ok, parent);
        box.setObjectName("probeMissing");
        box.exec();
        return;
    }
    ScanDialog dlg(parent, full, exe);
    dlg.exec();
}

namespace {

// VEGAS's About box, with Reno's facts: General, Computer, Components, Multimedia Devices and Copyrights and Patents,
// one page at a time under the tabs. Laid out as VEGAS's (the logo tile at the left of General, the licence lines under
// the product, a rule, the notice; a caption over a box of text on the other pages), but with layouts rather than
// VEGAS's pixel positions, so text of any size fits (wrapped where it is long) and the box follows the window when it
// is resized.
class AboutDialog : public QDialog {
public:
    explicit AboutDialog(QWidget* parent) : QDialog(parent)
    {
        setObjectName("aboutDialog");
        setWindowTitle("About Reno");
        QVBoxLayout* outer = new QVBoxLayout(this);
        outer->setContentsMargins(7, 7, 7, 7);
        outer->setSpacing(0);
        QTabBar* tabs = addTabsAndPages(outer);
        addGeneralPage();
        addComputerPage();
        addComponentsPage();
        addDevicesPage();
        addCopyrightsPage();
        QObject::connect(tabs, &QTabBar::currentChanged, this, [this](int i) { showPage(i); });
        showPage(0);
        QHBoxLayout* buttons = new QHBoxLayout();
        buttons->setContentsMargins(0, 6, 0, 0);
        buttons->addStretch(1);
        QPushButton* ok = new QPushButton("OK", this);
        ok->setMinimumWidth(75);
        ok->setDefault(true);
        QObject::connect(ok, &QPushButton::clicked, this, &QDialog::accept);
        buttons->addWidget(ok);
        outer->addLayout(buttons);
        // VEGAS's box is 530 x 352 inside its frame: that, or what the text needs if more
        resize(sizeHint().expandedTo(QSize(530, 352)));
    }

private:
    void showPage(int i) { stack_->setCurrentIndex(i); }

    // The tabs over a bordered pane holding one page at a time.
    QTabBar* addTabsAndPages(QVBoxLayout* outer)
    {
        QTabBar* tabs = new QTabBar(this);
        tabs->setObjectName("aboutTabs");
        tabs->setDrawBase(false);
        tabs->setExpanding(false);
        tabs->setUsesScrollButtons(false);
        for (const char* t : {"General", "Computer", "Components", "Multimedia Devices", "Copyrights and Patents"}) tabs->addTab(t);
        outer->addWidget(tabs, 0, Qt::AlignLeft);
        QFrame* pane = new QFrame(this);
        pane->setObjectName("aboutPane");
        pane->setStyleSheet(lightDialogsOn() ? QString("QFrame#aboutPane { background: #ffffff; border: 1px solid #d9d9d9; }")
                                             : QString("QFrame#aboutPane { background: %1; border: 1px solid #5a5a5a; }")
                                                   .arg(QApplication::palette().color(QPalette::Window).name()));
        QVBoxLayout* pl = new QVBoxLayout(pane);
        pl->setContentsMargins(1, 1, 1, 1);
        stack_ = new QStackedWidget(pane);
        // (the pane's border is for the pane only, not every widget inside it)
        stack_->setStyleSheet("QStackedWidget { border: none; }");
        pl->addWidget(stack_);
        outer->addWidget(pane, 1);
        for (int i = 0; i < 5; ++i) {
            QWidget* pg = new QWidget(stack_);
            stack_->addWidget(pg);
            pages_.push_back(pg);
        }
        return tabs;
    }

    QLabel* label(int page, const QString& text, bool wrap = false)
    {
        QLabel* l = new QLabel(text, pages_[(size_t)page]);
        l->setWordWrap(wrap);
        l->setAlignment(Qt::AlignLeft | Qt::AlignTop);
        l->setTextInteractionFlags(Qt::TextSelectableByMouse);
        return l;
    }

    // A page that is a caption over a box of text.
    QPlainTextEdit* box(int page, const QString& caption, const QString& text)
    {
        QVBoxLayout* v = new QVBoxLayout(pages_[(size_t)page]);
        v->setContentsMargins(8, 8, 8, 8);
        v->setSpacing(4);
        QLabel* l = label(page, caption);
        l->setTextInteractionFlags(Qt::NoTextInteraction);
        QPlainTextEdit* e = new QPlainTextEdit(text, pages_[(size_t)page]);
        e->setReadOnly(true);
        l->setBuddy(e);
        v->addWidget(l);
        v->addWidget(e, 1);
        return e;
    }

    // The logo on a dark tile, framed in the logo's own orange (VEGAS's box frames its logo in its blue).
    static QPixmap logoTile()
    {
        QImage tile(77, 77, QImage::Format_ARGB32);
        tile.fill(QColor(14, 14, 14));
        QPainter p(&tile);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        const QImage mark = renoLogo(57);
        p.drawImage((77 - mark.width()) / 2, (77 - mark.height()) / 2, mark);
        p.setPen(QPen(QColor(241, 59, 0), 3));
        p.drawRect(QRect(1, 1, 75, 75));
        p.end();
        return QPixmap::fromImage(tile);
    }

    // General: the logo tile, the product, its licence.
    void addGeneralPage()
    {
        QWidget* pg = pages_[0];
        QHBoxLayout* h = new QHBoxLayout(pg);
        h->setContentsMargins(8, 12, 12, 8);
        h->setSpacing(14);
        QLabel* logo = new QLabel(pg);
        logo->setObjectName("aboutLogo");
        logo->setPixmap(logoTile());
        logo->setFixedSize(77, 77);
        h->addWidget(logo, 0, Qt::AlignTop);
        QVBoxLayout* v = new QVBoxLayout();
        v->setSpacing(1);
        h->addLayout(v, 1);
        QLabel* name = label(0, "Reno");
        QFont bf = name->font();
        bf.setBold(true);
        name->setFont(bf);
        v->addWidget(name);
        v->addWidget(label(0, QString("Version %1").arg(renoVersion())));
        v->addWidget(label(0, "Opens VEGAS Pro projects and hosts the same plug-ins.", true));
        v->addWidget(label(0, "Free software; see Copyrights and Patents.", true));
        v->addSpacing(14);
        v->addWidget(label(0, "This product is licensed to:"));
        QLabel* who = label(0, "Everyone: no license is needed", true);
        who->setContentsMargins(15, 0, 0, 0);
        v->addWidget(who);
        v->addSpacing(12);
        QGridLayout* g = new QGridLayout();
        g->setContentsMargins(18, 0, 0, 0);
        g->setHorizontalSpacing(16);
        g->setVerticalSpacing(1);
        g->addWidget(label(0, "Serial Number:"), 0, 0);
        g->addWidget(label(0, "Not required"), 0, 1);
        g->addWidget(label(0, "Machine ID:"), 1, 0);
        g->addWidget(label(0, QSysInfo::machineHostName()), 1, 1);
        g->setColumnStretch(1, 1);
        v->addLayout(g);
        v->addSpacing(10);
        QFrame* rule = new QFrame(pg);
        rule->setFrameShape(QFrame::HLine);
        rule->setFrameShadow(QFrame::Sunken);
        v->addWidget(rule);
        v->addSpacing(6);
        v->addWidget(label(0, "Notice: Reno reads and writes VEGAS Pro project files (.veg) and hosts OpenFX and VST plug-ins, but it is not made by, "
                              "or connected with, the makers of VEGAS Pro. VEGAS and the names of the plug-ins belong to their owners.",
                           true));
        v->addStretch(1);
    }

    // Computer: the operating system, the processor and the displays.
    void addComputerPage()
    {
        QString computer = QString("Operating System\r\n  Platform: %1 (%2)\r\n  Version: %3\r\n\r\nProcessor\r\n  Architecture: %4\r\n  Logical processors: %5\r\n")
                               .arg(QSysInfo::prettyProductName(), QString::number(QSysInfo::WordSize) + "-bit", QSysInfo::kernelVersion(),
                                    QSysInfo::currentCpuArchitecture(), QString::number(QThread::idealThreadCount()));
        computer += "\r\nDisplays\r\n";
        for (QScreen* sc : QGuiApplication::screens())
            computer += QString("  %1: %2 x %3 at %4 dpi\r\n").arg(sc->name()).arg(sc->geometry().width()).arg(sc->geometry().height()).arg((int)sc->logicalDotsPerInch());
        box(1, "&Computer properties:", computer);
    }

    // Components: where the program is and the versions of the libraries it uses.
    void addComponentsPage()
    {
        QString comps = QString("Application\r\n    Path: %1\r\n    Version: %2\r\n\r\nLibraries\r\n    FFmpeg: %3\r\n    Qt: %4\r\n")
                            .arg(QDir::toNativeSeparators(QCoreApplication::applicationFilePath()), renoVersion(), qs(mediaBackendVersion()), QString::fromLatin1(qVersion()));
        box(2, "&Component information:", comps)->setObjectName("aboutFacts");
    }

    // Multimedia Devices: the sound device playing uses.
    void addDevicesPage()
    {
        QString sound = gPlayback ? qs(gPlayback->audioDeviceName()) : QString();
        if (sound.isEmpty()) sound = "not opened yet (it is opened when you first play)";
        box(3, "&Multimedia devices info:", QString("CD Drives:\r\n    Reno reads no audio CDs\r\n\r\nSound device:\r\n    %1\r\n").arg(sound));
    }

    // Copyrights and Patents: the licences of the libraries and headers Reno uses.
    void addCopyrightsPage()
    {
        QVBoxLayout* v = new QVBoxLayout(pages_[4]);
        v->setContentsMargins(12, 12, 12, 8);
        v->setSpacing(10);
        v->addWidget(label(4, "The following copyrights apply:"));
        QLabel* c1 = label(4, "OpenFX headers and the VST 2 interface header: BSD 3-Clause license, used to host video and sound effect plug-ins. "
                              "FFmpeg: GNU LGPL 2.1 or later, loaded as separate libraries.",
                           true);
        QLabel* c2 = label(4, "Qt: GNU Lesser General Public License (LGPL) version 3, used for the interface.", true);
        c1->setObjectName("aboutNotices1");
        c2->setObjectName("aboutNotices2");
        v->addWidget(c1);
        v->addWidget(c2);
        v->addStretch(1);
    }

    QStackedWidget* stack_ = nullptr;
    std::vector<QWidget*> pages_;
};

}  // namespace

void showAbout(QWidget* parent)
{
    AboutDialog dlg(parent);
    dlg.exec();
}

}  // namespace app
}  // namespace reno
