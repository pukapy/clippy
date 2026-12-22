#pragma once

#include "ClippyCore/Domain/Clip.h"
#include "ClippyCore/Paste/PasteMode.h"
#include "ClippyCore/Security/HelloStatus.h"

#include <functional>
#include <string_view>

namespace clippy::views
{
/// The few things the popup window may ask of the application.
///
/// The popup is a view. It must not know about the tray icon, the paste pipeline or how the application shuts down.
/// So the view states what it needs, in its own folder, and the composition root (Host/AppHost) implements it and
/// hands it over at start-up: the dependency points from Host to Views, never back. The popup sees only these verbs
/// and never reaches for a global "App::Current()". Settings have an interface of their own, ISettingsHost.
///
/// UI thread only.
class IPopupHost
{
public:
    virtual ~IPopupHost() = default;

    /// Puts the clip back on the clipboard and, depending on mode, pastes it into the app the user came from.
    /// On success the popup hides; when the clipboard is busy, a warning sound plays and the popup stays open.
    virtual void Paste(ClipId id, paste::PasteMode mode) = 0;

    /// Puts text on the clipboard (the text found in a picture, say) and hides the popup. Clippy records the copy
    /// like any other.
    virtual void CopyText(std::wstring_view text) = 0;

    /// The popup changed the history (pinned, deleted, cleared); refresh whatever shows its state.
    virtual void OnHistoryChanged() = 0;

    /// Asks Windows Hello to confirm the user, in front of the popup, and unlocks the history when its answer lets
    /// them through (security::ConfirmsUser). done receives the answer, once; the popup may have been hidden by then.
    virtual void Unlock(std::function<void(security::HelloStatus)> done) = 0;

    /// Ends the application. Returns at once; the teardown runs on the next turn of the dispatcher.
    virtual void Quit() = 0;
};
}  // namespace clippy::views
