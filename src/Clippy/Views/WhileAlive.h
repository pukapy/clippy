#pragma once

#include <functional>
#include <utility>

namespace clippy::views
{
/// A callback that runs body only while the object behind weak is alive, and does nothing once it is gone. XAML
/// objects hand callbacks to timers, other views and the thread pool, all of which can outlive them; this replaces the
/// [weak = get_weak()] { if (auto self = weak.get()) ... } around each one.
///
/// body receives the object, then the callback's own arguments. A member function works too:
///     WhileAlive(get_weak(), &PopupWindow::TogglePinSelected)
template <class Weak, class Body>
[[nodiscard]] auto WhileAlive(Weak weak, Body body)
{
    return [weak = std::move(weak), body = std::move(body)](auto&&... args) {
        if (auto self = weak.get())
        {
            std::invoke(body, *self, std::forward<decltype(args)>(args)...);
        }
    };
}
}  // namespace clippy::views
