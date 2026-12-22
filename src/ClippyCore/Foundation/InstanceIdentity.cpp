#include "ClippyCore/Foundation/InstanceIdentity.h"

#include "ClippyCore/Foundation/Text.h"

#include <cstdint>
#include <format>
#include <string_view>

namespace clippy
{
namespace
{
/// 64-bit FNV-1a: short, and the same in every process and every build, unlike std::hash.
std::uint64_t Fnv1a(std::wstring_view text) noexcept
{
    std::uint64_t hash = 14695981039346656037ULL;
    for (const wchar_t ch : text)
    {
        hash ^= static_cast<std::uint64_t>(ch);
        hash *= 1099511628211ULL;
    }
    return hash;
}

/// One spelling per folder: absolute, normalized, lower case, without a trailing separator.
std::wstring CanonicalFolder(const std::filesystem::path& folder)
{
    std::filesystem::path normal = std::filesystem::absolute(folder).lexically_normal();
    if (!normal.has_filename() && normal.has_relative_path())
    {
        normal = normal.parent_path();
    }
    return text::ToLower(normal.native());
}
}  // namespace

InstanceIdentity InstalledInstance()
{
    return { .mutexName = L"Local\\Clippy.SingleInstance", .windowTitle = L"Clippy", .test = false };
}

InstanceIdentity TestInstance(const std::filesystem::path& dataFolder)
{
    const std::wstring key = std::format(L"{:016x}", Fnv1a(CanonicalFolder(dataFolder)));
    return { .mutexName = L"Local\\Clippy.Test." + key, .windowTitle = L"Clippy (test " + key + L")", .test = true };
}
}  // namespace clippy
