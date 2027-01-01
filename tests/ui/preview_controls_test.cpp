// The built-in effects' on-screen controls over the Video Preview (issue #28): Picture In Picture's outline is where its picture
// is drawn, dragging it moves and sizes it; Titles & Text's box moves the text; White Balance's neutral color is picked with a
// click. Also: Event Pan/Crop's switches and Sync Cursor are kept (issue #27), and the effect lists show nothing of their hidden
// group headings (issue #30), and the full-screen preview closes with the main window (issue #32).
//
//   preview_controls_test <output folder>
//
// QT_QPA_PLATFORM=offscreen. What the controls look like (OpenGL) is not checked here: see overlay_test.
#include "../../src/app/mainwindow.h"
#include "../../src/app/editdialogs.h"
#include "../../src/app/fxwindow.h"
#include "../../src/app/panels.h"
#include "../../src/app/playback.h"
#include "ofxInteract.h"
#include "uitestlib.h"
#include <QAction>
#include <QApplication>
#include <QDir>
#include <QPushButton>
#include <QSettings>
#include <QToolButton>
#include <QTreeWidget>
#include <cmath>

using namespace reno;
using namespace reno::app;
using uitest::check;

namespace {

const std::string V = "com.vegascreativesoftware:";
AppState& st() { return AppState::get(); }

std::vector<double> value(uint64_t slot, const char* name)
{
    ofx::Instance* inst = st().fx.video(slot);
    ofx::Param* p = inst ? inst->params.find(name) : nullptr;
    return p ? p->value : std::vector<double>();
}
void set(uint64_t slot, const char* name, const std::vector<double>& v)
{
    ofx::Instance* inst = st().fx.video(slot);
    if (ofx::Param* p = inst ? inst->params.find(name) : nullptr) st().fxEditStep(slot, "Set", [&] { inst->userSetValue(p, v, 0); });
}
std::string str(const std::vector<double>& v)
{
    std::string s;
    for (double x : v) s += strfmt("%s%.3f", s.empty() ? "" : ",", x);
    return s;
}
bool is(const std::vector<double>& v, double a, double b, double eps = 0.015) { return v.size() == 2 && std::fabs(v[0] - a) < eps && std::fabs(v[1] - b) < eps; }
QPoint pt(const QPointF& p) { return QPoint((int)std::lround(p.x()), (int)std::lround(p.y())); }

uint64_t videoEvent()
{
    for (const Track& t : st().project().tracks)
        if (t.type == TrackType::Video)
            for (const Event& e : t.events) return e.id;
    return 0;
}
FxTarget eventTarget(uint64_t ev)
{
    FxTarget t;
    t.kind = FxTarget::Event;
    t.id = ev;
    return t;
}

}  // namespace

int main(int argc, char** argv)
{
    QApplication qapp(argc, argv);
    QApplication::setOrganizationName("RenoPreviewControlsTest");
    QApplication::setApplicationName("preview_controls_test");
    QSettings().clear();
    applyTheme();
    const QString out = QApplication::arguments().value(1, "previewcontrolsout");
    QDir().mkpath(out);
    uitest::setup({}, {});
    AppState& app = st();
    Playback draw;

    MainWindow w;
    w.resize(1600, 900);
    w.show();
    uitest::settle(400);
    PreviewWidget* pv = w.preview();
    QWidget* pic = pv->pictureWidget();
    auto show = [&](const FxTarget& t, uint64_t slot) {
        w.openFx(t, slot);
        uitest::settle(500);
    };

    QPointF corner0, corner1;           // the image's bottom left and top right in the preview

    // ---------------------------------------------------------------- Picture In Picture
    app.newProject();
    const uint64_t solid = app.addGeneratedMedia(V + "solidcolor", "Solid Color");
    app.addMediaToTimeline(solid, 0.0);
    app.setCursor(1.0);
    {
        set(app.project().findMedia(solid)->generator.id, "Color", {1, 1, 1, 1});
        const FxTarget target = eventTarget(videoEvent());
        const uint64_t slot = app.addVideoFx(target, V + "pictureinpicture", "Picture In Picture");
        show(target, slot);
        check(pv->overlayActive(), "Picture In Picture has on-screen controls");
        ofx::Instance* inst = app.fx.video(slot);
        const double W = app.project().settings.width, H = app.project().settings.height;
        ofx::Instance::OverlayArgs a;
        a.pixelScale[0] = a.pixelScale[1] = 0.1;
        corner0 = pv->canonicalToView(0, 0);
        corner1 = pv->canonicalToView(W, H);
        // where a press is taken (inside the outline) is where the picture is drawn, whatever the settings
        struct Case { const char* what; double mode, sx, sy, shear, angle, lx, ly; } cases[] = {
            {"as added", 0, 0.5, 0.5, 0, 0, 0.5, 0.5}, {"turned and moved", 0, 0.4, 0.5, 0, 30, 0.4, 0.6}, {"parallelogram", 1, 0.5, 0.3, 0.5, 0, 0.5, 0.5},
            {"turned parallelogram", 1, 0.3, 0.5, -0.6, 200, 0.55, 0.45}, {"free form", 2, 0.5, 0.5, 0, 0, 0.5, 0.5}};
        for (const Case& c : cases) {
            set(slot, "KeepProportions", {c.mode});
            set(slot, "Scale", {c.sx});
            set(slot, "DistortionScaleY", {c.sy});
            set(slot, "DistortionShear", {c.shear});
            set(slot, "Angle", {c.angle});
            set(slot, "Location", {c.lx, c.ly});
            if (c.mode == 2) { set(slot, "CornerTL", {0.1, 0.9}); set(slot, "CornerBR", {0.8, 0.15}); }
            const QImage im = draw.renderNow(1.0).convertToFormat(QImage::Format_RGB32);
            int wrong = 0, inside = 0, all = 0;
            for (int j = 1; j < 39; ++j)
                for (int i = 1; i < 59; ++i) {
                    const double x = (i + 0.37) / 60.0, y = (j + 0.29) / 40.0;      // (never right on a corner, whose handle reaches out)
                    auto lit = [&](double fx, double fy) { return qGray(im.pixel(std::min(im.width() - 1, std::max(0, (int)(fx * im.width()))), std::min(im.height() - 1, std::max(0, (int)((1 - fy) * im.height()))))) > 20; };
                    const bool on = lit(x, y);
                    if (lit(x - 0.006, y) != on || lit(x + 0.006, y) != on || lit(x, y - 0.01) != on || lit(x, y + 0.01) != on) continue;   // (at the edge)
                    const bool taken = inst->overlayPen(kOfxInteractActionPenDown, a, x * W, y * H, 1.0, 0, 0);
                    if (taken) inst->overlayPen(kOfxInteractActionPenUp, a, x * W, y * H, 0.0, 0, 0);
                    ++all;
                    inside += on;
                    wrong += taken != on;
                }
            check(all > 1500 && inside > 50 && wrong == 0, std::string("the outline is where the picture is drawn: ") + c.what, strfmt("%d of %d wrong, %d inside", wrong, all, inside));
        }
        set(slot, "KeepProportions", {0});
        set(slot, "Scale", {0.5});
        set(slot, "Angle", {0});
        set(slot, "Location", {0.5, 0.5});
        uitest::settle(200);
        uitest::mouseDrag(pic, pt(pv->canonicalToView(W * 0.5, H * 0.5)), pt(pv->canonicalToView(W * 0.6, H * 0.4)));
        check(is(value(slot, "Location"), 0.6, 0.4), "dragging the picture moves it", str(value(slot, "Location")));
        check(app.undoName() == "Edit \"Picture In Picture\" On Screen", "as one undo step", app.undoName());
        app.undo();
        check(is(value(slot, "Location"), 0.5, 0.5), "undo puts it back", str(value(slot, "Location")));
        uitest::mouseDrag(pic, pt(pv->canonicalToView(W * 0.75, H * 0.75)), pt(pv->canonicalToView(W * 0.9, H * 0.9)));
        check(value(slot, "Scale").size() == 1 && std::fabs(value(slot, "Scale")[0] - 0.8) < 0.02 && is(value(slot, "Location"), 0.5, 0.5), "dragging a corner sizes it", str(value(slot, "Scale")));
        const std::string undo = app.undoName();
        uitest::mouseDrag(pic, pt(pv->canonicalToView(W * 0.02, H * 0.5)), pt(pv->canonicalToView(W * 0.08, H * 0.5)));
        check(value(slot, "Scale").size() == 1 && std::fabs(value(slot, "Scale")[0] - 0.8) < 0.02 && is(value(slot, "Location"), 0.5, 0.5) && app.undoName() == undo, "a drag outside it does nothing");
        w.fxWindow()->close();
        uitest::settle(100);
    }

    // ---------------------------------------------------------------- Titles & Text
    {
        app.newProject();
        const uint64_t m = app.addGeneratedMedia(V + "titlesandtext", "Titles & Text");
        app.addMediaToTimeline(m, 2.0);
        app.setCursor(3.0);
        FxTarget target;
        target.kind = FxTarget::Generator;
        target.id = m;
        const uint64_t slot = app.project().findMedia(m)->generator.id;
        show(target, slot);
        check(pv->overlayActive(), "Titles & Text has on-screen controls");
        const double W = app.project().settings.width, H = app.project().settings.height;
        const std::vector<double> at0 = value(slot, "Location");
        if (at0.size() == 2) {
            uitest::mouseDrag(pic, pt(pv->canonicalToView(W * at0[0], H * at0[1])), pt(pv->canonicalToView(W * (at0[0] - 0.2), H * (at0[1] + 0.25))));
            check(is(value(slot, "Location"), at0[0] - 0.2, at0[1] + 0.25), "dragging the text moves it", str(at0) + " -> " + str(value(slot, "Location")));
            const std::vector<double> at1 = value(slot, "Location");
            uitest::mouseDrag(pic, pt(pv->canonicalToView(W * 0.9, H * 0.1)), pt(pv->canonicalToView(W * 0.8, H * 0.2)));
            check(value(slot, "Location") == at1, "a drag away from the text does nothing");
            app.undo();
            check(is(value(slot, "Location"), at0[0], at0[1]), "undo puts it back", str(value(slot, "Location")));
        }
        app.setCursor(0.5);
        check(!pv->overlayActive(), "no controls while no event shows the text");
        app.setCursor(3.0);
        // the event's Pan/Crop moves the text: the box goes with it
        const QPointF before = pv->canonicalToView(W * 0.5, H * 0.5);
        app.edit("Crop", [&](Project& p) {
            PanCropKey k;
            k.cx = 0.25;
            p.findEvent(videoEvent())->panCrop.push_back(k);
        });
        uitest::settle(100);
        const QPointF after = pv->canonicalToView(W * 0.5, H * 0.5);
        check(after.x() > before.x() + 20 && std::fabs(after.y() - before.y()) < 2, "and follows the event's Pan/Crop", strfmt("%.1f -> %.1f", before.x(), after.x()));
        w.fxWindow()->close();
        uitest::settle(100);
    }

    // ---------------------------------------------------------------- White Balance
    {
        app.newProject();
        std::string err;
        const uint64_t m = app.importMedia("synthpic:3", &err);
        app.addMediaToTimeline(m, 0.0);
        app.setCursor(1.0);
        const QImage plain = draw.renderNow(1.0).convertToFormat(QImage::Format_RGB32);
        const FxTarget target = eventTarget(videoEvent());
        const uint64_t slot = app.addVideoFx(target, V + "whitebalance", "White Balance");
        show(target, slot);
        QPushButton* button = nullptr;
        for (QPushButton* b : w.fxWindow()->findChildren<QPushButton*>())
            if (b->text().contains("neutral")) button = b;
        check(button != nullptr, "White Balance has its Select neutral color button");
        if (button) {
            const std::vector<double> none = value(slot, "WhiteColor");
            button->click();
            check(pv->pickingPoint() && value(slot, "WhiteColor") == none, "it waits for a click in the preview");
            button->click();
            check(!pv->pickingPoint(), "pressed again, it no longer does");
            for (const QPointF& f : {QPointF(0.3, 0.7), QPointF(0.7, 0.35)}) {
                button->click();
                uitest::mouseClick(pic, pt(QPointF(corner0.x() + (corner1.x() - corner0.x()) * f.x(), corner0.y() + (corner1.y() - corner0.y()) * f.y())));
                uitest::settle(200);
                const QColor want = plain.pixelColor((int)(f.x() * plain.width()), (int)((1 - f.y()) * plain.height()));
                const std::vector<double> c = value(slot, "WhiteColor");
                check(c.size() >= 3 && std::fabs(c[0] - want.redF()) < 0.12 && std::fabs(c[1] - want.greenF()) < 0.12 && std::fabs(c[2] - want.blueF()) < 0.12,
                      "the click picks the source's color there", str(c) + strfmt(" want %.3f,%.3f,%.3f", want.redF(), want.greenF(), want.blueF()));
                check(!pv->pickingPoint(), "and ends the picking");
            }
            app.undo();
            app.undo();
            check(value(slot, "WhiteColor") == none, "each pick is one undo step", str(value(slot, "WhiteColor")));
        }
        w.fxWindow()->close();
        uitest::settle(100);
    }

    // ---------------------------------------------------------------- Pan/Crop's switches and Sync Cursor (issue #27)
    {
        const uint64_t ev = videoEvent();
        auto open = [&]() -> QWidget* {
            openPanCrop(nullptr, &draw, ev);
            uitest::settle(200);
            for (QWidget* t : QApplication::topLevelWidgets())
                if (t->isVisible() && t->findChild<QWidget*>("boxView")) return t;
            return nullptr;
        };
        const std::map<QString, bool> first = {{"syncCursor", true}, {"lockAspect", true}, {"sizeAboutCenter", true}, {"enableSnapping", false}, {"preventMoveX", false}};
        QWidget* pc = open();
        check(pc != nullptr, "Event Pan/Crop opens");
        auto btn = [&](const QString& n) { return pc->findChild<QToolButton*>(n); };
        bool ok = pc != nullptr;
        if (pc)
            for (const auto& s : first) ok = ok && btn(s.first) && btn(s.first)->isChecked() == s.second;
        check(ok, "its switches start as VEGAS's");
        if (ok) {
            for (const auto& s : first) btn(s.first)->click();
            pc->close();
            uitest::settle(200);
            pc = open();
            bool kept = pc != nullptr;
            if (pc)
                for (const auto& s : first) kept = kept && btn(s.first)->isChecked() != s.second;
            check(kept, "and stay as they were left when it is opened again");
            // Sync Cursor off, the timeline's cursor moved, on again: the window shows the timeline's place at once
            app.setCursor(2.0);
            uitest::settle(100);
            const QImage off = pc->grab().toImage();
            btn("syncCursor")->click();
            uitest::settle(100);
            uitest::shot(pc, out + "/pancrop_synced.png");
            QWidget* strip = pc->findChild<QWidget*>("keyStrip");
            check(off != pc->grab().toImage(), "Sync Cursor turned on again moves its cursor to the timeline's", strip ? "" : "(no strip)");
            pc->close();
            uitest::settle(100);
        }
        QSettings().remove("keyframeSwitches");
    }

    // ---------------------------------------------------------------- the effect lists' hidden headings (issue #30)
    {
        FxBrowser b(FxBrowser::VideoFx);
        b.resize(500, 420);
        b.show();
        uitest::settle(200);
        QTreeWidget* t = b.findChild<QTreeWidget*>("fxTree");
        QTreeWidgetItem* head = t ? t->topLevelItem(0) : nullptr;
        check(head && head->childCount() > 0, "Video FX lists plug-ins");
        if (head) {
            const QImage im = t->viewport()->grab().toImage().convertToFormat(QImage::Format_RGB32);
            const QRect r = t->visualItemRect(head);
            bool clean = true;
            for (int y = std::max(0, r.top()); y <= r.bottom() && y < im.height(); ++y)
                for (int x = 1; x < im.width(); ++x) clean = clean && im.pixel(x, y) == im.pixel(0, y);
            check(clean && !head->text(0).isEmpty(), "nothing of the hidden group heading shows above them", strfmt("row %d px", r.height()));
        }
        uitest::shot(&b, out + "/fxlist.png");
    }

    // ---------------------------------------------------------------- the full-screen preview goes with the main window (issue #32)
    {
        auto monitor = []() -> QWidget* {
            for (QWidget* t : QApplication::topLevelWidgets())
                if (t->objectName() == "externalMonitor" && t->isVisible()) return t;
            return nullptr;
        };
        QAction* a = w.findChild<QAction*>("externalMonitor");
        if (a) a->trigger();
        uitest::settle(200);
        check(monitor() != nullptr, "Preview on External Monitor opens its window");
        QSettings().setValue("prefs/confirmExit", false);
        w.close();
        uitest::settle(200);
        check(!w.isVisible() && !monitor(), "closing the main window closes it too");
    }
    return uitest::summary();
}
