#pragma once

#include "ClippyCore/Foundation/Bytes.h"

#include <span>
#include <string_view>
#include <type_traits>

namespace clippy::security
{
/// Incremental SHA-256 through Windows CNG (bcrypt.dll). Clippy uses it to recognize identical clips (the content
/// hash), never to protect secrets.
///
/// Calls chain: Sha256().Update("text").Update(body).Finish(). Every call, the constructor included, throws
/// clippy::Error if CNG fails.
class Sha256
{
public:
    Sha256();
    ~Sha256();
    Sha256(const Sha256&) = delete;
    Sha256& operator=(const Sha256&) = delete;

    /// Appends raw bytes to the message; a string_view is hashed as its chars (e.g. an ASCII tag).
    Sha256& Update(std::span<const std::uint8_t> data);
    Sha256& Update(std::string_view bytes);

    /// Hashes the UTF-16 code units, little-endian as they are in memory.
    Sha256& Update(std::wstring_view text);

    /// Hashes the object representation of a plain value (e.g. an image width). Meant for scalars: padding bytes
    /// inside a struct would make the hash unpredictable.
    template <class T>
        requires std::is_trivially_copyable_v<T>
    Sha256& UpdateValue(const T& value)
    {
        return Update(std::span(reinterpret_cast<const std::uint8_t*>(&value), sizeof(T)));
    }

    /// The digest of everything appended. Call it once: CNG does not allow the object to be used afterwards.
    [[nodiscard]] Hash256 Finish();

private:
    /// The CNG hash object, a BCRYPT_HASH_HANDLE.
    void* m_hash = nullptr;
};
}  // namespace clippy::security
