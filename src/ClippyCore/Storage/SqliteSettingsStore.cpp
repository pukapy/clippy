#include "ClippyCore/Storage/SqliteSettingsStore.h"

#include "ClippyCore/Foundation/Text.h"
#include "ClippyCore/Storage/Database.h"

#include <charconv>

namespace clippy::storage
{
namespace
{
// Row keys in the settings table. Existing databases use them: never rename one.
namespace keys
{
constexpr std::string_view kRecordingPaused = "recording_paused";
constexpr std::string_view kWelcomeShown = "welcome_shown";
constexpr std::string_view kMaxHistoryBytes = "max_history_bytes";
constexpr std::string_view kExcludedApps = "excluded_apps";
constexpr std::string_view kHotkey = "hotkey";
constexpr std::string_view kTheme = "theme";
constexpr std::string_view kRecognizeText = "recognize_text";
constexpr std::string_view kLockEnabled = "lock_enabled";
constexpr std::string_view kLockGraceMinutes = "lock_grace_minutes";
}  // namespace keys

/// The longest grace period a stored value may hold. Anything outside zero to this is damage, not a choice.
constexpr std::chrono::minutes kMaxLockGracePeriod = std::chrono::hours(24);

std::wstring FromBool(bool value)
{
    return value ? L"1" : L"0";
}

/// The whole text as a number, or fallback when it is anything else.
std::int64_t ParseInt64(std::string_view text, std::int64_t fallback) noexcept
{
    std::int64_t value = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    return error == std::errc() && end == text.data() + text.size() ? value : fallback;
}

/// Stored as "<modifiers>,<key>", e.g. "9,86" for Win+Alt+V; "0,0" is no shortcut.
std::wstring FromHotkey(const Hotkey& hotkey)
{
    return std::to_wstring(hotkey.modifiers) + L"," + std::to_wstring(hotkey.key);
}

Hotkey ParseHotkey(std::string_view text) noexcept
{
    const std::size_t comma = text.find(',');
    if (comma == std::string_view::npos)
    {
        return kDefaultHotkey;
    }
    const std::int64_t modifiers = ParseInt64(text.substr(0, comma), -1);
    const std::int64_t key = ParseInt64(text.substr(comma + 1), -1);
    if (modifiers < 0 || modifiers > 0xF || key < 0 || key > 0xFF)
    {
        return kDefaultHotkey;
    }
    return Hotkey{ static_cast<std::uint32_t>(modifiers), static_cast<std::uint32_t>(key) };
}

std::wstring FromTheme(Theme theme)
{
    switch (theme)
    {
    case Theme::Light:
        return L"light";
    case Theme::Dark:
        return L"dark";
    case Theme::System:
        break;
    }
    return L"system";
}

Theme ParseTheme(std::string_view text) noexcept
{
    if (text == "light")
    {
        return Theme::Light;
    }
    return text == "dark" ? Theme::Dark : Theme::System;
}

/// Stored in whole minutes. A damaged value falls back to zero, asking at every opening: the safe side of a lock.
std::chrono::minutes ParseLockGracePeriod(std::string_view text) noexcept
{
    const std::int64_t minutes = ParseInt64(text, -1);
    if (minutes < 0 || minutes > kMaxLockGracePeriod.count())
    {
        return std::chrono::minutes::zero();
    }
    return std::chrono::minutes(static_cast<std::chrono::minutes::rep>(minutes));
}
}  // namespace

SqliteSettingsStore::SqliteSettingsStore(Database& database) noexcept : m_database(database)
{
}

// Unknown keys are ignored and missing keys keep their defaults, so older and newer versions can share a database.
Settings SqliteSettingsStore::Load()
{
    Settings settings;
    const auto lock = m_database.Lock();
    Statement rows = m_database.Prepare("SELECT key, value FROM settings;");
    while (rows.Step())
    {
        const std::string key = rows.Utf8(0);
        const std::string value = rows.Utf8(1);
        if (key == keys::kRecordingPaused)
        {
            settings.recordingPaused = value == "1";
        }
        else if (key == keys::kWelcomeShown)
        {
            settings.welcomeShown = value == "1";
        }
        else if (key == keys::kMaxHistoryBytes)
        {
            settings.maxHistoryBytes = ParseInt64(value, kDefaultMaxHistoryBytes);
        }
        else if (key == keys::kExcludedApps)
        {
            settings.excludedApps = text::SplitLines(text::ToUtf16(value));
        }
        else if (key == keys::kHotkey)
        {
            settings.hotkey = ParseHotkey(value);
        }
        else if (key == keys::kTheme)
        {
            settings.theme = ParseTheme(value);
        }
        else if (key == keys::kRecognizeText)
        {
            settings.recognizeText = value != "0";
        }
        else if (key == keys::kLockEnabled)
        {
            settings.lockEnabled = value == "1";
        }
        else if (key == keys::kLockGraceMinutes)
        {
            settings.lockGracePeriod = ParseLockGracePeriod(value);
        }
    }
    return settings;
}

void SqliteSettingsStore::Save(const Settings& settings)
{
    const auto lock = m_database.Lock();
    Transaction transaction(m_database);
    Statement upsert = m_database.Prepare("INSERT OR REPLACE INTO settings(key, value) VALUES(?, ?);");
    const auto put = [&](std::string_view key, const std::wstring& value) {
        upsert.Bind(1, key).Bind(2, value).Run();
        upsert.Reset();
    };
    put(keys::kRecordingPaused, FromBool(settings.recordingPaused));
    put(keys::kWelcomeShown, FromBool(settings.welcomeShown));
    put(keys::kMaxHistoryBytes, std::to_wstring(settings.maxHistoryBytes));
    put(keys::kExcludedApps, text::Join(settings.excludedApps, L"\n"));
    put(keys::kHotkey, FromHotkey(settings.hotkey));
    put(keys::kTheme, FromTheme(settings.theme));
    put(keys::kRecognizeText, FromBool(settings.recognizeText));
    put(keys::kLockEnabled, FromBool(settings.lockEnabled));
    put(keys::kLockGraceMinutes, std::to_wstring(settings.lockGracePeriod.count()));
    transaction.Commit();
}
}  // namespace clippy::storage
