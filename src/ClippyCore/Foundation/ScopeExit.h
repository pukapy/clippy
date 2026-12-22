#pragma once

#include <utility>

namespace clippy
{
/// Calls the callback when the scope ends, however it is left (return or exception). Meant for C APIs without an
/// RAII wrapper, e.g. pairing OpenClipboard with CloseClipboard on every return path:
///
///     const ScopeExit closeClipboard([] { CloseClipboard(); });
///
/// The callback must not throw: it runs in a destructor.
template <class Callback>
class [[nodiscard]] ScopeExit
{
public:
    explicit ScopeExit(Callback callback) noexcept : m_callback(std::move(callback)) {}

    ~ScopeExit() { m_callback(); }

    ScopeExit(const ScopeExit&) = delete;
    ScopeExit& operator=(const ScopeExit&) = delete;

private:
    Callback m_callback;
};
}  // namespace clippy
