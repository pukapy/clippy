#pragma once

#include <windows.h>

#include <filesystem>
#include <utility>

namespace clippy::platform
{
/// Owns an HICON and destroys it (DestroyIcon) when it goes away. Move-only; may be empty.
class UniqueIcon
{
public:
    UniqueIcon() = default;
    explicit UniqueIcon(HICON icon) noexcept : m_icon(icon) {}
    UniqueIcon(UniqueIcon&& other) noexcept : m_icon(std::exchange(other.m_icon, nullptr)) {}
    UniqueIcon& operator=(UniqueIcon&& other) noexcept
    {
        if (this != &other)
        {
            Reset(std::exchange(other.m_icon, nullptr));
        }
        return *this;
    }
    UniqueIcon(const UniqueIcon&) = delete;
    UniqueIcon& operator=(const UniqueIcon&) = delete;
    ~UniqueIcon() { Reset(nullptr); }

    /// The handle, still owned by this object; null when empty.
    [[nodiscard]] HICON Get() const noexcept { return m_icon; }
    explicit operator bool() const noexcept { return m_icon != nullptr; }

private:
    void Reset(HICON icon) noexcept
    {
        if (m_icon != nullptr)
        {
            DestroyIcon(m_icon);
        }
        m_icon = icon;
    }

    HICON m_icon = nullptr;
};

/// The executable's main icon at about sizePixels square, or an empty handle. Reads the file, so keep it off the
/// UI thread; like most shell APIs it needs COM on the calling thread.
[[nodiscard]] UniqueIcon ExtractAppIcon(const std::filesystem::path& executable, int sizePixels);
}  // namespace clippy::platform
