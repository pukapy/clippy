#pragma once

#include "ClippyCore/Foundation/Bytes.h"

#include <optional>
#include <span>
#include <string_view>

namespace clippy
{
/// Icons of the apps clips were copied from: PNGs keyed by executable path (case-insensitive). The capture thread
/// extracts an icon once per app and saves it; the popup loads it for its rows. Storage/SqliteAppIconCache
/// implements it.
///
/// Safe to call from several threads; storage failures throw clippy::Error.
class IAppIconCache
{
public:
    virtual ~IAppIconCache() = default;

    /// Whether an icon is stored for this executable, so each app's icon is extracted only once.
    [[nodiscard]] virtual bool Contains(std::wstring_view exePath) = 0;

    /// The stored PNG, or nullopt when there is none.
    [[nodiscard]] virtual std::optional<Bytes> Load(std::wstring_view exePath) = 0;

    /// Stores a PNG for this executable, replacing any earlier one.
    virtual void Save(std::wstring_view exePath, std::span<const std::uint8_t> png) = 0;
};
}  // namespace clippy
