#pragma once

#include "ClippyCore/Foundation/Bytes.h"

#include <windows.h>

#include <span>
#include <utility>

namespace clippy::security
{
/// Owns key material and zeroes it when destroyed or assigned over, so no stray copies of the database key linger in
/// memory. Wiping uses SecureZeroMemory, which the optimizer may not remove. Move-only; a moved-from key is empty.
class SecretKey
{
public:
    SecretKey() = default;

    /// Takes ownership of bytes. Pass an rvalue: copying into the parameter would leave an unwiped original.
    explicit SecretKey(clippy::Bytes bytes) noexcept : m_bytes(std::move(bytes)) {}

    SecretKey(SecretKey&& other) noexcept : m_bytes(std::move(other.m_bytes)) {}

    SecretKey& operator=(SecretKey&& other) noexcept
    {
        if (this != &other)
        {
            Wipe();
            m_bytes = std::move(other.m_bytes);
        }
        return *this;
    }

    SecretKey(const SecretKey&) = delete;
    SecretKey& operator=(const SecretKey&) = delete;

    ~SecretKey() { Wipe(); }

    /// The key bytes; valid until this key is destroyed, moved from or assigned to.
    [[nodiscard]] std::span<const std::uint8_t> Data() const noexcept { return m_bytes; }

    /// True for a default-constructed or moved-from key.
    [[nodiscard]] bool Empty() const noexcept { return m_bytes.empty(); }

private:
    void Wipe() noexcept
    {
        if (!m_bytes.empty())
        {
            SecureZeroMemory(m_bytes.data(), m_bytes.size());
            m_bytes.clear();
        }
    }

    clippy::Bytes m_bytes;
};
}  // namespace clippy::security
