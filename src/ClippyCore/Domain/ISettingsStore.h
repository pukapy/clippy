#pragma once

#include "ClippyCore/Domain/Settings.h"

namespace clippy
{
/// Persistence for Settings; Storage/SqliteSettingsStore implements it. Safe to call from several threads; storage
/// failures throw clippy::Error.
class ISettingsStore
{
public:
    virtual ~ISettingsStore() = default;

    /// Stored settings, with defaults for anything never saved.
    [[nodiscard]] virtual Settings Load() = 0;

    /// Replaces the stored settings with these, all at once.
    virtual void Save(const Settings& settings) = 0;
};
}  // namespace clippy
