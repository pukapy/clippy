#pragma once

#include <shared_mutex>
#include <utility>

namespace clippy
{
/// A reference that its owner can withdraw while other threads may still try to use it. Thread-safe.
///
/// The popup searches and loads images on the thread pool, but the repository they read belongs to AppHost and is
/// destroyed with it. Instead of a plain pointer, such work holds a std::shared_ptr<Revocable<T>>. Before destroying
/// the object, its owner calls Revoke(): that waits for calls already running and turns every later one into a
/// no-op. The Revocable itself stays alive until the last piece of work lets go of it, so late callers stay safe.
template <typename T>
class Revocable
{
public:
    /// object must stay alive until Revoke() has returned.
    explicit Revocable(T& object) noexcept : m_object(&object) {}

    Revocable(const Revocable&) = delete;
    Revocable& operator=(const Revocable&) = delete;

    /// Calls action(object) and returns true, or returns false without calling it once access is revoked.
    /// Any number of calls may run at the same time; exceptions from action propagate to the caller.
    template <typename Action>
    bool Use(Action&& action)
    {
        std::shared_lock lock(m_mutex);
        if (m_object == nullptr)
        {
            return false;
        }
        std::forward<Action>(action)(*m_object);
        return true;
    }

    /// Waits until running Use() calls have returned, then makes every later call a no-op.
    /// Must not be called from inside Use(): it would wait for itself.
    void Revoke()
    {
        std::unique_lock lock(m_mutex);
        m_object = nullptr;
    }

private:
    std::shared_mutex m_mutex;
    T* m_object;
};
}  // namespace clippy
