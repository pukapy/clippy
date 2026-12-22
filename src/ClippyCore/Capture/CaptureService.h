#pragma once

#include "ClippyCore/Capture/CapturePolicy.h"
#include "ClippyCore/Clipboard/ClipboardSnapshot.h"
#include "ClippyCore/Domain/IAppIconCache.h"
#include "ClippyCore/Domain/IClipRepository.h"

#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <optional>
#include <thread>

namespace clippy::imaging
{
class ImageCodec;
}

namespace clippy::capture
{
class AppNameResolver;
class ClipFactory;

/// The capture pipeline: clipboard snapshots in, stored clips out.
///
/// Owns one background thread. The UI thread only takes the snapshot (milliseconds); classification, image decoding,
/// hashing, thumbnails, icon extraction and database writes all happen on the capture thread, so they never block
/// the UI.
///
/// Submit and SetPolicy may be called from any thread. The repository, icon cache and handler are used on the
/// capture thread only; give the service a database connection of its own so captures never wait for UI queries.
class CaptureService
{
public:
    /// Called on the capture thread after a clip was stored (or an identical one bumped). Not called for
    /// snapshots that were skipped: excluded app, nothing worth keeping, or an error (which is logged).
    using CapturedHandler = std::function<void(const AddResult&)>;

    /// Starts the capture thread. clips and icons must outlive the service; onCaptured may be empty.
    CaptureService(IClipRepository& clips, IAppIconCache& icons, CapturePolicy policy, CapturedHandler onCaptured);

    /// Stops the capture thread and waits for it. Snapshots already queued are still stored first.
    ~CaptureService();
    CaptureService(const CaptureService&) = delete;
    CaptureService& operator=(const CaptureService&) = delete;

    /// Queues a snapshot and returns immediately. When 64 snapshots are already waiting (someone copying in a
    /// tight loop), the oldest is dropped.
    void Submit(clipboard::ClipboardSnapshot snapshot);

    /// Takes effect for every snapshot not yet being processed, including those already queued.
    void SetPolicy(CapturePolicy policy);

    /// Trims the history to the policy's size limit soon, on the capture thread (after the limit was lowered,
    /// say), instead of waiting for the next scheduled trim.
    void RequestTrim();

private:
    /// Work for the capture thread: a snapshot to store and/or a trim, with the policy in force when it was
    /// taken off the queue.
    struct Job
    {
        std::optional<clipboard::ClipboardSnapshot> snapshot;
        CapturePolicy policy;
        bool trim = false;
    };

    /// The capture thread: creates its own COM apartment, image codec and app-name cache, then works off jobs.
    void Run(std::stop_token stop);

    /// Blocks until a snapshot is queued or a trim requested; nullopt once stopping with nothing left to do.
    [[nodiscard]] std::optional<Job> WaitForJob(std::stop_token stop);

    /// Classifies and stores one snapshot (unless policy excludes its app), and caches its app's icon.
    /// Returns whether a clip was stored.
    bool Store(const clipboard::ClipboardSnapshot& snapshot, const CapturePolicy& policy, const ClipFactory& factory,
               AppNameResolver& appNames, imaging::ImageCodec& codec);

    IClipRepository& m_clips;
    IAppIconCache& m_icons;
    CapturedHandler m_onCaptured;

    std::mutex m_mutex;
    std::condition_variable_any m_wake;
    std::deque<clipboard::ClipboardSnapshot> m_queue;
    CapturePolicy m_policy;
    bool m_trimRequested = false;

    /// Declared last: destroyed (stopped and joined) first, while all it uses still exists.
    std::jthread m_thread;
};
}  // namespace clippy::capture
