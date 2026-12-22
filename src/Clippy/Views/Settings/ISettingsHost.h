#pragma once

#include "ClippyCore/Domain/Settings.h"
#include "ClippyCore/Security/HelloStatus.h"

#include <cstdint>
#include <functional>
#include <string>

namespace clippy::views
{
/// How much the history holds right now.
struct HistoryUsage
{
    std::int64_t clips = 0;

    /// Size on disk, search index included.
    std::int64_t bytes = 0;
};

/// What ISettingsHost::ApplySettings managed to apply.
enum class ApplySettingsResult
{
    /// Every setting took effect.
    Applied,

    /// Another app holds the new shortcut, so the previous one stays; every other setting took effect.
    ShortcutTaken,
};

/// What the settings page may read and change: the settings and the few facts and actions that go with them.
///
/// Like IPopupHost, the view states what it needs and the composition root (Host/AppHost) provides it, so the page
/// never touches the registry, the global shortcut or the capture pipeline itself.
///
/// UI thread only.
class ISettingsHost
{
public:
    virtual ~ISettingsHost() = default;

    [[nodiscard]] virtual Settings CurrentSettings() const = 0;

    /// Applies the settings at once and saves them.
    virtual ApplySettingsResult ApplySettings(const Settings& settings) = 0;

    /// Whether Clippy starts at Windows sign-in (a per-user Run entry; no administrator rights involved).
    [[nodiscard]] virtual bool LaunchesAtSignIn() const = 0;
    virtual void SetLaunchesAtSignIn(bool enabled) = 0;

    [[nodiscard]] virtual HistoryUsage Usage() = 0;

    /// Whether Windows can find text in pictures for this user: it needs an OCR language installed.
    [[nodiscard]] virtual bool CanRecognizeText() const = 0;

    /// Whether Windows Hello can confirm this user, which the lock needs. done receives the answer, once.
    virtual void CheckWindowsHello(std::function<void(security::HelloStatus)> done) = 0;

    /// Asks Windows Hello to confirm the user, in front of the popup, before the lock is turned on or off; reason
    /// says which, in the prompt. done receives the answer, once.
    virtual void ConfirmUser(std::wstring reason, std::function<void(security::HelloStatus)> done) = 0;

    /// The folder that holds the encrypted history and its key.
    [[nodiscard]] virtual std::wstring DataFolder() const = 0;

    /// Opens DataFolder() in Explorer.
    virtual void OpenDataFolder() = 0;
};
}  // namespace clippy::views
