#pragma once

#include <objbase.h>

namespace clippy::platform
{
/// Initializes COM on the current thread for this object's lifetime, as a single-threaded apartment by default. WIC
/// and the shell icon APIs need it.
///
/// Create it before, and destroy it after, every COM object the thread uses. It uninitializes only when its own
/// initialization succeeded, so it is harmless on a thread where COM already runs in another apartment model.
class ComApartment
{
public:
    explicit ComApartment(DWORD model = COINIT_APARTMENTTHREADED) noexcept
        : m_initialized(SUCCEEDED(CoInitializeEx(nullptr, model | COINIT_DISABLE_OLE1DDE)))
    {
    }

    ~ComApartment()
    {
        if (m_initialized)
        {
            CoUninitialize();
        }
    }

    ComApartment(const ComApartment&) = delete;
    ComApartment& operator=(const ComApartment&) = delete;

private:
    bool m_initialized = false;
};
}  // namespace clippy::platform
