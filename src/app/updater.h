// Updates from Reno's GitHub releases (github.com/nrgst183/Reno): Help > Check for Software Updates, and, with
// Preferences > Reno "Check for updates when Reno starts" set (off unless turned on), a quiet check a few seconds after
// the window opens. A newer release is offered; on Windows "Update Now" downloads its zip, and once Reno has closed a
// small PowerShell script copies it over Reno's folder and starts Reno again. Elsewhere the release page is opened.
#pragma once
class QWidget;

namespace reno {
namespace app {
namespace updater {

// the automatic check (does nothing while the preference is off, or if a check ran in the last 12 hours)
void checkAtStartup(QWidget* window);
// Help > Check for Software Updates: also says when Reno is up to date or the check failed
void checkNow(QWidget* window);
// called by main() after the window has gone: starts the installer of a downloaded update, if there is one
void installPending();

}  // namespace updater
}  // namespace app
}  // namespace reno
