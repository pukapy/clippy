#pragma once

#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

namespace clippy
{
/// Default size limit of the history: 2 GiB.
inline constexpr std::int64_t kDefaultMaxHistoryBytes = std::int64_t{ 2 } * 1024 * 1024 * 1024;

/// Password managers whose copies are never recorded (lower-case executable names).
[[nodiscard]] std::vector<std::wstring> DefaultExcludedApps();

/// Modifier flags of a Hotkey. The values are those of Windows' MOD_* constants, so they pass straight to
/// RegisterHotKey.
namespace hotkey_modifiers
{
inline constexpr std::uint32_t kAlt = 0x0001;
inline constexpr std::uint32_t kControl = 0x0002;
inline constexpr std::uint32_t kShift = 0x0004;
inline constexpr std::uint32_t kWin = 0x0008;
}  // namespace hotkey_modifiers

/// A system-wide keyboard shortcut: modifier flags (hotkey_modifiers) and a virtual-key code ('A'-'Z', '0'-'9'
/// or a VK_* value). A key of zero means no shortcut at all.
struct Hotkey
{
    std::uint32_t modifiers = 0;
    std::uint32_t key = 0;

    [[nodiscard]] bool IsSet() const noexcept { return key != 0; }
    friend bool operator==(const Hotkey&, const Hotkey&) = default;
};

/// Win+Alt+V: next to Windows' own Win+V clipboard history, and free on a stock Windows 11.
inline constexpr Hotkey kDefaultHotkey{ hotkey_modifiers::kWin | hotkey_modifiers::kAlt, 'V' };

/// How the popup looks.
enum class Theme
{
    /// Follows the app mode chosen in Windows' settings.
    System,

    Light,
    Dark,
};

/// The user's choices. Anything never saved keeps the default given here.
struct Settings
{
    /// Recording is off until resumed, across restarts too.
    bool recordingPaused = false;

    /// The first-run welcome notification has been shown.
    bool welcomeShown = false;

    /// The history is trimmed back under this many bytes by deleting the least recently used unpinned clips.
    std::int64_t maxHistoryBytes = kDefaultMaxHistoryBytes;

    /// Executable names (e.g. "keepass.exe", any letter case) whose copies are never recorded.
    std::vector<std::wstring> excludedApps = DefaultExcludedApps();

    /// Opens the popup from anywhere. Not IsSet() for none; the tray icon always works.
    Hotkey hotkey = kDefaultHotkey;

    Theme theme = Theme::System;

    /// Pictures are searched for text (OCR, on this PC), so screenshots can be found by what they show.
    bool recognizeText = true;

    /// Windows Hello (the PIN, face or fingerprint the user signs in with) must confirm the user before the popup
    /// shows the history. The rules are security::AppLock's.
    bool lockEnabled = false;

    /// With the lock on: after an unlock, the popup opens without asking again until it has stayed closed this long.
    /// Zero asks at every opening. Locking the PC, sleep and switching users lock Clippy at once regardless.
    std::chrono::minutes lockGracePeriod{ 0 };
};
}  // namespace clippy
