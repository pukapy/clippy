#pragma once

#include "ClippyCore/Domain/Clip.h"

#include <string>
#include <unordered_map>

namespace clippy::capture
{
/// Friendly app names for clips: "Google Chrome" rather than "chrome.exe". The name is the executable's description,
/// falling back to its file name.
///
/// Results are cached per executable. Not thread-safe; give each thread its own resolver.
class AppNameResolver
{
public:
    /// Empty only when the source is unknown (neither an executable path nor a name).
    [[nodiscard]] std::wstring Resolve(const ClipSource& source);

private:
    /// Resolved names, keyed by lower-case executable path.
    std::unordered_map<std::wstring, std::wstring> m_names;
};
}  // namespace clippy::capture
