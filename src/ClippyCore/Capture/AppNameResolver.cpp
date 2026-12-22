#include "ClippyCore/Capture/AppNameResolver.h"

#include "ClippyCore/Foundation/Text.h"
#include "ClippyCore/Platform/ProcessInfo.h"

#include <filesystem>

namespace clippy::capture
{
// Reading a version resource touches the disk, hence the per-executable cache.
std::wstring AppNameResolver::Resolve(const ClipSource& source)
{
    if (source.exePath.empty())
    {
        return std::filesystem::path(source.exeName).stem().wstring();
    }

    const std::wstring key = text::ToLower(source.exePath);
    if (const auto cached = m_names.find(key); cached != m_names.end())
    {
        return cached->second;
    }

    std::wstring name = platform::QueryFileDescription(source.exePath);
    if (name.empty())
    {
        name = std::filesystem::path(source.exePath).stem().wstring();
    }
    return m_names.emplace(key, std::move(name)).first->second;
}
}  // namespace clippy::capture
