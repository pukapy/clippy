#pragma once

#include "ClippyCore/Foundation/Bytes.h"

#include <span>

namespace clippy::security
{
/// Encrypts plain for the current Windows account (DPAPI user scope, with Clippy's entropy). Only the same account
/// can decrypt it, because DPAPI derives the wrapping key from the account's credentials; Clippy uses this to wrap
/// the database key. Never shows UI. Throws clippy::Error on failure.
[[nodiscard]] Bytes ProtectForCurrentUser(std::span<const std::uint8_t> plain);

/// Decrypts a blob made by ProtectForCurrentUser. Throws clippy::Error when the blob was protected by a different
/// account or is damaged. The result is secret: move it into a SecretKey rather than copying it.
[[nodiscard]] Bytes UnprotectForCurrentUser(std::span<const std::uint8_t> blob);
}  // namespace clippy::security
