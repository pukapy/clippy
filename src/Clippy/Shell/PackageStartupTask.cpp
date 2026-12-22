#include "pch.h"
#include "Shell/PackageStartupTask.h"

#include "ClippyCore/Foundation/Error.h"
#include "ClippyCore/Platform/ComApartment.h"

#include <future>

namespace clippy::shell
{
namespace
{
using winrt::Windows::ApplicationModel::StartupTask;
using winrt::Windows::ApplicationModel::StartupTaskState;

/// Runs work on a worker thread in the multithreaded apartment and returns its result, or rethrows.
///
/// StartupTask's methods are asynchronous, and C++/WinRT must not block on them on the UI thread (an STA). Each call
/// runs on a worker thread instead, and the caller waits for it: Windows answers within milliseconds, and the
/// interface stays as simple as the Run key it stands in for.
template <typename Work>
auto InWorkerApartment(Work work)
{
    return std::async(std::launch::async,
                      [work = std::move(work)] {
                          const platform::ComApartment apartment(COINIT_MULTITHREADED);
                          return work();
                      })
        .get();
}

bool IsOn(StartupTaskState state)
{
    return state == StartupTaskState::Enabled || state == StartupTaskState::EnabledByPolicy;
}
}  // namespace

PackageStartupTask::PackageStartupTask(std::wstring taskId) : m_taskId(std::move(taskId))
{
}

bool PackageStartupTask::IsEnabled() const
{
    return InWorkerApartment([this] { return IsOn(StartupTask::GetAsync(m_taskId).get().State()); });
}

void PackageStartupTask::SetEnabled(bool enabled)
{
    InWorkerApartment([this, enabled] {
        const StartupTask task = StartupTask::GetAsync(m_taskId).get();
        if (!enabled)
        {
            task.Disable();
            return;
        }
        if (!IsOn(task.RequestEnableAsync().get()))
        {
            throw Error("Start with Windows: Clippy is switched off under Settings > Apps > Startup, which only "
                        "the user can change");
        }
    });
}
}  // namespace clippy::shell
