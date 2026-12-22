#include "ClippyCore/Capture/CaptureService.h"

#include "ClippyCore/Capture/AppNameResolver.h"
#include "ClippyCore/Capture/ClipFactory.h"
#include "ClippyCore/Foundation/Log.h"
#include "ClippyCore/Imaging/ImageCodec.h"
#include "ClippyCore/Platform/AppIcon.h"
#include "ClippyCore/Platform/ComApartment.h"

#include <utility>

namespace clippy::capture
{
namespace
{
/// Snapshots waiting for the capture thread. Past this the oldest is dropped, so someone copying in a tight
/// loop keeps the newest.
constexpr std::size_t kMaxQueuedSnapshots = 64;

/// A trim also optimizes and vacuums the database, so it runs once per batch of captures, not per clip.
constexpr int kCapturesBetweenTrims = 25;

/// Pixels. Sharp in the list even at high display scaling.
constexpr int kAppIconSize = 64;
}  // namespace

CaptureService::CaptureService(IClipRepository& clips, IAppIconCache& icons, CapturePolicy policy,
                               CapturedHandler onCaptured)
    : m_clips(clips), m_icons(icons), m_onCaptured(std::move(onCaptured)), m_policy(std::move(policy))
{
    m_thread = std::jthread([this](std::stop_token stop) { Run(stop); });
}

CaptureService::~CaptureService()
{
    m_thread.request_stop();
    m_wake.notify_all();
}

void CaptureService::Submit(clipboard::ClipboardSnapshot snapshot)
{
    {
        const std::lock_guard lock(m_mutex);
        if (m_queue.size() >= kMaxQueuedSnapshots)
        {
            m_queue.pop_front();
        }
        m_queue.push_back(std::move(snapshot));
    }
    m_wake.notify_one();
}

void CaptureService::SetPolicy(CapturePolicy policy)
{
    const std::lock_guard lock(m_mutex);
    m_policy = std::move(policy);
}

void CaptureService::RequestTrim()
{
    {
        const std::lock_guard lock(m_mutex);
        m_trimRequested = true;
    }
    m_wake.notify_one();
}

std::optional<CaptureService::Job> CaptureService::WaitForJob(std::stop_token stop)
{
    std::unique_lock lock(m_mutex);
    if (!m_wake.wait(lock, stop, [this] { return !m_queue.empty() || m_trimRequested; }))
    {
        return std::nullopt;  // stopping, and nothing is left to do
    }
    Job job{ std::nullopt, m_policy, std::exchange(m_trimRequested, false) };
    if (!m_queue.empty())
    {
        job.snapshot = std::move(m_queue.front());
        m_queue.pop_front();
    }
    return job;
}

// The history is trimmed to its size limit every few captures rather than after each one.
void CaptureService::Run(std::stop_token stop)
{
    const platform::ComApartment com;  // WIC and the shell icon APIs need COM on this thread
    imaging::ImageCodec codec;
    const ClipFactory factory(codec);
    AppNameResolver appNames;
    int capturesSinceTrim = 0;

    while (auto job = WaitForJob(stop))
    {
        if (job->snapshot && Store(*job->snapshot, job->policy, factory, appNames, codec))
        {
            ++capturesSinceTrim;
        }
        if (job->trim || capturesSinceTrim >= kCapturesBetweenTrims)
        {
            capturesSinceTrim = 0;
            log::Guard(L"Trim the history", [&] { m_clips.TrimToSize(job->policy.MaxHistoryBytes()); });
        }
    }
}

// One failing clip is logged and skipped; it never stops the pipeline.
bool CaptureService::Store(const clipboard::ClipboardSnapshot& snapshot, const CapturePolicy& policy,
                           const ClipFactory& factory, AppNameResolver& appNames, imaging::ImageCodec& codec)
{
    if (!policy.AllowsSource(snapshot.source))
    {
        return false;
    }
    bool stored = false;
    log::Guard(L"Capture a clip", [&] {
        std::optional<NewClip> clip = factory.Create(snapshot);
        if (!clip)
        {
            return;  // nothing worth keeping
        }
        clip->source.appName = appNames.Resolve(clip->source);

        const AddResult result = m_clips.Add(*clip);
        const std::wstring& exePath = clip->source.exePath;
        if (!exePath.empty() && !m_icons.Contains(exePath))
        {
            if (const auto icon = platform::ExtractAppIcon(exePath, kAppIconSize))
            {
                m_icons.Save(exePath, codec.EncodeIconPng(icon.Get()));
            }
        }
        stored = true;
        if (m_onCaptured)
        {
            m_onCaptured(result);
        }
    });
    return stored;
}
}  // namespace clippy::capture
