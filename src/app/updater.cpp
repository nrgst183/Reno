// Updates from Reno's GitHub releases (updater.h).
#include "updater.h"
#include "logo.h"
#include "vprefs.h"
#include <QApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMessageBox>
#include <QPointer>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>
#include <QWidget>
#include <QProgressDialog>
#ifdef RENO_HAVE_NETWORK
#  include <QJsonArray>
#  include <QJsonDocument>
#  include <QJsonObject>
#  include <QNetworkAccessManager>
#  include <QNetworkReply>
#  include <QNetworkRequest>
#endif
#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#  include <shellapi.h>
#endif
#include <vector>

namespace reno {
namespace app {
namespace updater {

namespace {

const char* kLatestApi = "https://api.github.com/repos/nrgst183/Reno/releases/latest";
const char* kReleasesPage = "https://github.com/nrgst183/Reno/releases/latest";

// the release file this build updates from (empty: none it can install itself, the release page is opened)
QString assetName()
{
#if defined(_WIN32) && defined(RENO_WINDOWS7)
    return "reno-windows7-x64.zip";
#elif defined(_WIN32)
    return "reno-windows-x64.zip";
#else
    return QString();
#endif
}

// "v1.6.2" / "1.6" -> {1, 6, 2}
std::vector<int> versionParts(QString s)
{
    s = s.trimmed();
    if (s.startsWith('v') || s.startsWith('V')) s = s.mid(1);
    std::vector<int> v;
    for (const QString& p : s.split('.')) {
        int n = 0;
        for (QChar c : p) {
            if (!c.isDigit()) break;
            n = n * 10 + c.digitValue();
        }
        v.push_back(n);
    }
    while (!v.empty() && v.back() == 0) v.pop_back();
    return v;
}

bool newer(const QString& tag, const QString& current) { return versionParts(tag) > versionParts(current); }

QString pendingZip;   // a downloaded update that installPending() puts in

#ifdef RENO_HAVE_NETWORK
struct Release {
    QString tag, notes, page, assetUrl;
};

QNetworkRequest request(const QUrl& url)
{
    QNetworkRequest r(url);
    r.setHeader(QNetworkRequest::UserAgentHeader, QString("Reno/%1").arg(renoVersion()));
    r.setRawHeader("Accept", "application/vnd.github+json");
    r.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    r.setTransferTimeout(30000);
    return r;
}

QNetworkAccessManager* net()
{
    static QNetworkAccessManager* m = new QNetworkAccessManager(qApp);
    return m;
}

void download(QWidget* window, const Release& rel)
{
    const QString dir = QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation)).filePath("reno-update");
    QDir().mkpath(dir);
    const QString path = QDir(dir).filePath(assetName());
    auto* file = new QFile(path);
    if (!file->open(QIODevice::WriteOnly)) {
        QMessageBox::warning(window, "Reno Update", "Could not write " + QDir::toNativeSeparators(path));
        delete file;
        return;
    }
    auto* progress = new QProgressDialog(QString("Downloading Reno %1...").arg(rel.tag), "Cancel", 0, 100, window);
    progress->setWindowTitle("Reno Update");
    progress->setWindowModality(Qt::WindowModal);
    progress->setMinimumDuration(0);
    progress->setAutoClose(false);
    progress->setAutoReset(false);
    progress->setValue(0);
    QNetworkReply* reply = net()->get(request(QUrl(rel.assetUrl)));
    QObject::connect(reply, &QNetworkReply::readyRead, file, [reply, file] { file->write(reply->readAll()); });
    QObject::connect(reply, &QNetworkReply::downloadProgress, progress, [progress](qint64 got, qint64 total) {
        if (total > 0) progress->setValue((int)(got * 100 / total));
    });
    QObject::connect(progress, &QProgressDialog::canceled, reply, &QNetworkReply::abort);
    QPointer<QWidget> w(window);
    QObject::connect(reply, &QNetworkReply::finished, reply, [reply, file, progress, path, rel, w] {
        file->write(reply->readAll());
        file->close();
        const bool ok = reply->error() == QNetworkReply::NoError && file->size() > 0;
        const QString err = reply->errorString();
        const bool canceled = reply->error() == QNetworkReply::OperationCanceledError;
        delete file;
        reply->deleteLater();
        progress->deleteLater();
        if (!ok) {
            QFile::remove(path);
            if (!canceled && w) QMessageBox::warning(w, "Reno Update", "The download failed:\n" + err);
            return;
        }
        pendingZip = path;
        if (!w) return;
        QMessageBox::information(w, "Reno Update",
                                 QString("Reno %1 has been downloaded. Reno will now close, put it in and start again.").arg(rel.tag));
        // (closing asks to save the project as always; if that is cancelled, the update goes in when Reno is next closed)
        w->window()->close();
    });
}

void offer(QWidget* window, const Release& rel, bool asked)
{
    QMessageBox box(window);
    box.setWindowTitle("Reno Update");
    box.setIcon(QMessageBox::Information);
    box.setText(QString("Reno %1 is available. You have %2.").arg(rel.tag, renoVersion()));
    if (!rel.notes.trimmed().isEmpty()) box.setDetailedText(rel.notes);
    const bool canInstall = !rel.assetUrl.isEmpty();
    QPushButton* now = box.addButton(canInstall ? "Update Now" : "Open Download Page", QMessageBox::AcceptRole);
    QPushButton* skip = asked ? nullptr : box.addButton("Skip This Version", QMessageBox::DestructiveRole);
    box.addButton("Later", QMessageBox::RejectRole);
    box.setDefaultButton(now);
    box.exec();
    if (box.clickedButton() == now) {
        if (canInstall) download(window, rel);
        else QDesktopServices::openUrl(QUrl(rel.page));
    } else if (skip && box.clickedButton() == skip) {
        QSettings().setValue("update/skipVersion", rel.tag);
    }
}

void check(QWidget* window, bool asked)
{
    QSettings().setValue("update/lastCheck", QDateTime::currentDateTimeUtc());
    QNetworkReply* reply = net()->get(request(QUrl(kLatestApi)));
    QPointer<QWidget> w(window);
    QObject::connect(reply, &QNetworkReply::finished, reply, [reply, w, asked] {
        reply->deleteLater();
        if (!w) return;
        if (reply->error() != QNetworkReply::NoError) {
            if (asked) QMessageBox::warning(w, "Reno Update", "Could not reach GitHub:\n" + reply->errorString());
            return;
        }
        const QJsonObject o = QJsonDocument::fromJson(reply->readAll()).object();
        Release rel;
        rel.tag = o.value("tag_name").toString();
        rel.notes = o.value("body").toString();
        rel.page = o.value("html_url").toString(kReleasesPage);
        const QString want = assetName();
        for (const QJsonValue& a : o.value("assets").toArray())
            if (!want.isEmpty() && a.toObject().value("name").toString() == want)
                rel.assetUrl = a.toObject().value("browser_download_url").toString();
        if (rel.tag.isEmpty() || !newer(rel.tag, renoVersion())) {
            if (asked) QMessageBox::information(w, "Reno Update", QString("Reno %1 is the latest version.").arg(renoVersion()));
            return;
        }
        if (!asked && QSettings().value("update/skipVersion").toString() == rel.tag) return;
        offer(w, rel, asked);
    });
}
#endif

}  // namespace

void checkAtStartup(QWidget* window)
{
#ifdef RENO_HAVE_NETWORK
    if (!vprefs::on("prefs/autoUpdate")) return;
    const QDateTime last = QSettings().value("update/lastCheck").toDateTime();
    if (last.isValid() && last.secsTo(QDateTime::currentDateTimeUtc()) < 12 * 3600) return;
    QPointer<QWidget> w(window);
    QTimer::singleShot(5000, window, [w] {
        if (w) check(w, false);
    });
#else
    (void)window;
#endif
}

void checkNow(QWidget* window)
{
#ifdef RENO_HAVE_NETWORK
    check(window, true);
#else
    QDesktopServices::openUrl(QUrl(kReleasesPage));
    (void)window;
#endif
}

void installPending()
{
#ifdef _WIN32
    if (pendingZip.isEmpty() || !QFileInfo::exists(pendingZip)) return;
    const QString dir = QFileInfo(pendingZip).absolutePath();
    const QString script = QDir(dir).filePath("install.ps1");
    // waits for this Reno to exit, unpacks the zip beside it, copies it over Reno's folder (robocopy, which retries files
    // still held for a moment), and starts Reno again; a failure is shown and written to update.log
    const char* text = R"PS(param([int]$ProcId, [string]$Zip, [string]$Dest, [string]$Exe)
$ErrorActionPreference = 'Stop'
$here = Split-Path -Parent $Zip
$log = Join-Path $here 'update.log'
try {
    try { Wait-Process -Id $ProcId -Timeout 120 -ErrorAction SilentlyContinue } catch {}
    $stage = Join-Path $here 'staged'
    if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
    New-Item -ItemType Directory $stage | Out-Null
    try {
        Add-Type -AssemblyName System.IO.Compression.FileSystem
        [IO.Compression.ZipFile]::ExtractToDirectory($Zip, $stage)
    } catch {
        $sh = New-Object -ComObject Shell.Application
        $sh.NameSpace($stage).CopyHere($sh.NameSpace($Zip).Items(), 0x14)
    }
    $items = @(Get-ChildItem $stage)
    if ($items.Count -eq 1 -and $items[0].PSIsContainer) { $stage = $items[0].FullName }
    if (-not (Test-Path (Join-Path $stage 'reno.exe'))) { throw 'The download has no reno.exe.' }
    & robocopy $stage $Dest /E /R:20 /W:1 /NFL /NDL /NJH /NJS /NP | Out-Null
    if ($LASTEXITCODE -ge 8) { throw "Copying the files into $Dest failed (robocopy $LASTEXITCODE)." }
    "updated $(Get-Date)" | Out-File $log
    Remove-Item $Zip -Force -ErrorAction SilentlyContinue
    Remove-Item (Join-Path $here 'staged') -Recurse -Force -ErrorAction SilentlyContinue
} catch {
    "failed $(Get-Date): $_" | Out-File $log
    Add-Type -AssemblyName System.Windows.Forms
    [System.Windows.Forms.MessageBox]::Show("Reno could not be updated:`n$_", 'Reno Update') | Out-Null
}
Start-Process -FilePath $Exe
)PS";
    QFile f(script);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return;
    f.write("\xEF\xBB\xBF");   // (Windows PowerShell 5 reads a file without a BOM as the ANSI code page)
    f.write(text);
    f.close();
    const QString appDir = QDir::toNativeSeparators(QCoreApplication::applicationDirPath());
    const QString exe = QDir::toNativeSeparators(QCoreApplication::applicationFilePath());
    // Reno's folder can't be written (Program Files): the script runs as administrator, Windows asks
    bool writable = false;
    {
        QFile probe(QDir(QCoreApplication::applicationDirPath()).filePath(".reno-update-probe"));
        writable = probe.open(QIODevice::WriteOnly);
        if (writable) probe.remove();
    }
    auto quote = [](const QString& s) { return "\"" + s + "\""; };
    const QString params = QString("-NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File %1 -ProcId %2 -Zip %3 -Dest %4 -Exe %5")
                               .arg(quote(QDir::toNativeSeparators(script)))
                               .arg(GetCurrentProcessId())
                               .arg(quote(QDir::toNativeSeparators(pendingZip)), quote(appDir), quote(exe));
    ShellExecuteW(nullptr, writable ? L"open" : L"runas", L"powershell.exe", (const wchar_t*)params.utf16(), nullptr, SW_HIDE);
    pendingZip.clear();
#endif
}

}  // namespace updater
}  // namespace app
}  // namespace reno
