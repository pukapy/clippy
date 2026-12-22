#pragma once

// Segoe Fluent Icons code points used across the UI, named here instead of scattered as magic numbers. Each is one
// private-use character of the font, written as an escape so it stays readable.
namespace clippy::presentation::glyphs
{
inline constexpr wchar_t kSearch[] = L"\uE721";
inline constexpr wchar_t kClipboard[] = L"\uE77F";
inline constexpr wchar_t kDocument[] = L"\uE8A5";
inline constexpr wchar_t kLink[] = L"\uE71B";
inline constexpr wchar_t kPicture[] = L"\uE8B9";
inline constexpr wchar_t kFolder[] = L"\uE8B7";

/// The "show in folder" command.
inline constexpr wchar_t kFolderOpen[] = L"\uE838";

inline constexpr wchar_t kOpenInWindow[] = L"\uE8A7";
inline constexpr wchar_t kPage[] = L"\uE7C3";
inline constexpr wchar_t kPin[] = L"\uE718";
inline constexpr wchar_t kUnpin[] = L"\uE77A";
inline constexpr wchar_t kCopy[] = L"\uE8C8";
inline constexpr wchar_t kFont[] = L"\uE8D2";
inline constexpr wchar_t kDelete[] = L"\uE74D";

/// The "never record this app" command.
inline constexpr wchar_t kLock[] = L"\uE72E";

inline constexpr wchar_t kRemove[] = L"\uE711";
inline constexpr wchar_t kSettings[] = L"\uE713";
inline constexpr wchar_t kBack[] = L"\uE72B";
}  // namespace clippy::presentation::glyphs
