#pragma once

#include "ClippyCore/Capture/ITextRecognizer.h"
#include "ClippyCore/Domain/IClipRepository.h"

#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>
#include <unordered_set>

namespace clippy::imaging
{
class ImageCodec;
}

namespace clippy::capture
{
/// Makes pictures searchable by the text in them: screenshots of a chat, a receipt, an error dialog. Searches image
/// clips for text with an ITextRecognizer and stores what it finds in the repository.
///
/// Runs on its own low-priority thread, one picture at a time, so it never competes with capturing or with the UI.
/// It finds its own work in the history (image clips not searched yet), which covers new clips, histories older than
/// text recognition, and clips copied while it was switched off, all the same way.
///
/// Wake() and SetEnabled() may be called from any thread. The repository and recognizer are used on the
/// service's thread only (the repository must allow that: SqliteClipRepository does).
class TextRecognitionService
{
public:
    /// Called on the service's thread after a clip's text was stored, whether or not any was found.
    using RecognizedHandler = std::function<void(ClipId)>;

    /// Starts the thread; it looks for work right away when enabled. clips and recognizer must outlive the
    /// service; onRecognized may be empty.
    TextRecognitionService(IClipRepository& clips, ITextRecognizer& recognizer, bool enabled,
                           RecognizedHandler onRecognized);

    /// Stops the thread and waits for it; a picture being read is finished first.
    ~TextRecognitionService();
    TextRecognitionService(const TextRecognitionService&) = delete;
    TextRecognitionService& operator=(const TextRecognitionService&) = delete;

    /// Looks for pictures that haven't been searched yet, e.g. after an image was captured.
    void Wake();

    /// Pauses or resumes the work; resuming also looks for pictures copied in the meantime.
    void SetEnabled(bool enabled);

private:
    /// Blocks until there may be work and the service is enabled; false once stopping.
    [[nodiscard]] bool WaitForWork(std::stop_token stop);

    [[nodiscard]] bool IsEnabled();

    /// The thread: waits for work, then drains the queue.
    void Run(std::stop_token stop);

    /// Works through the waiting pictures in batches, newest first, until none is left, the service is paused
    /// or it is stopping. unstorable lists clips whose result couldn't be stored; they are skipped.
    void DrainQueue(std::stop_token stop, imaging::ImageCodec& codec, std::unordered_set<ClipId>& unstorable);

    /// Reads one picture and stores its text; false when the result couldn't be stored. A picture that can't
    /// be read is stored with no text: it would fail the same way every time.
    [[nodiscard]] bool Recognize(ClipId id, imaging::ImageCodec& codec);

    /// The text in one picture: empty when the picture is gone or too small to hold any. Pictures larger than the
    /// recognizer takes are scaled down first. Throws when the picture can't be decoded or read.
    [[nodiscard]] std::wstring ReadText(ClipId id, imaging::ImageCodec& codec);

    IClipRepository& m_clips;
    ITextRecognizer& m_recognizer;
    RecognizedHandler m_onRecognized;

    std::mutex m_mutex;
    std::condition_variable_any m_wake;
    bool m_enabled;

    /// True at start so the service looks once: pictures may have arrived while Clippy wasn't running.
    bool m_workPending = true;

    /// Declared last: stopped and joined first, while everything it uses still exists.
    std::jthread m_thread;
};
}  // namespace clippy::capture
