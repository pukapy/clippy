#include "ClippyCore/Capture/TextRecognitionService.h"

#include "ClippyCore/Foundation/Log.h"
#include "ClippyCore/Imaging/ImageCodec.h"
#include "ClippyCore/Platform/ComApartment.h"

#include <windows.h>

#include <unordered_set>
#include <vector>

namespace clippy::capture
{
namespace
{
/// Pictures fetched per query. The queue is read again after each batch.
constexpr int kBatchSize = 16;

/// Pixels. Smaller pictures (icons, bullets) hold no readable text.
constexpr std::uint32_t kMinEdge = 16;
}  // namespace

TextRecognitionService::TextRecognitionService(IClipRepository& clips, ITextRecognizer& recognizer, bool enabled,
                                               RecognizedHandler onRecognized)
    : m_clips(clips), m_recognizer(recognizer), m_onRecognized(std::move(onRecognized)), m_enabled(enabled)
{
    m_thread = std::jthread([this](std::stop_token stop) { Run(stop); });
}

TextRecognitionService::~TextRecognitionService()
{
    m_thread.request_stop();
    m_wake.notify_all();
}

void TextRecognitionService::Wake()
{
    {
        const std::lock_guard lock(m_mutex);
        m_workPending = true;
    }
    m_wake.notify_one();
}

void TextRecognitionService::SetEnabled(bool enabled)
{
    {
        const std::lock_guard lock(m_mutex);
        m_enabled = enabled;
        m_workPending = m_workPending || enabled;
    }
    m_wake.notify_one();
}

bool TextRecognitionService::WaitForWork(std::stop_token stop)
{
    std::unique_lock lock(m_mutex);
    if (!m_wake.wait(lock, stop, [this] { return m_enabled && m_workPending; }))
    {
        return false;  // stopping
    }
    m_workPending = false;
    return true;
}

bool TextRecognitionService::IsEnabled()
{
    const std::lock_guard lock(m_mutex);
    return m_enabled;
}

// The thread runs in background mode (THREAD_MODE_BACKGROUND_BEGIN): lower CPU, disk and memory priority, so a backlog
// of screenshots never makes the PC feel slower. Its COM apartment is multithreaded because recognizers built on WinRT
// wait for asynchronous operations, which a single-threaded apartment does not allow.
void TextRecognitionService::Run(std::stop_token stop)
{
    SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_BEGIN);
    const platform::ComApartment com(COINIT_MULTITHREADED);
    imaging::ImageCodec codec;
    bool reportedUnavailable = false;

    std::unordered_set<ClipId> unstorable;

    while (WaitForWork(stop))
    {
        if (!m_recognizer.IsAvailable())
        {
            if (!reportedUnavailable)
            {
                log::Warning(L"Text in pictures can't be searched: Windows has no OCR language installed");
                reportedUnavailable = true;
            }
            continue;
        }
        DrainQueue(stop, codec, unstorable);
    }
}

void TextRecognitionService::DrainQueue(std::stop_token stop, imaging::ImageCodec& codec,
                                        std::unordered_set<ClipId>& unstorable)
{
    for (;;)
    {
        std::vector<ClipId> batch = log::Try(L"List pictures to search for text", [&] {
                                        return m_clips.ImagesAwaitingTextRecognition(kBatchSize);
                                    }).value_or(std::vector<ClipId>());
        std::erase_if(batch, [&](ClipId id) { return unstorable.contains(id); });
        if (batch.empty())
        {
            return;
        }
        for (const ClipId id : batch)
        {
            if (stop.stop_requested() || !IsEnabled())
            {
                return;  // stopping or paused: the rest stays queued in the history
            }
            if (!Recognize(id, codec))
            {
                unstorable.insert(id);  // its result couldn't be stored: don't fetch it again this session
            }
        }
    }
}

bool TextRecognitionService::Recognize(ClipId id, imaging::ImageCodec& codec)
{
    const std::wstring text = log::Try(L"Find text in a picture", [&] { return ReadText(id, codec); }).value_or(L"");
    if (!log::Guard(L"Store the text found in a picture", [&] { m_clips.SetRecognizedText(id, text); }))
    {
        return false;
    }
    if (m_onRecognized)
    {
        m_onRecognized(id);
    }
    return true;
}

std::wstring TextRecognitionService::ReadText(ClipId id, imaging::ImageCodec& codec)
{
    const std::optional<Bytes> png = m_clips.LoadPayload(id, payloads::kPng);
    if (!png)
    {
        return {};
    }
    imaging::Pixels pixels = codec.Decode(*png);
    if (pixels.width < kMinEdge || pixels.height < kMinEdge)
    {
        return {};
    }
    const std::uint32_t limit = m_recognizer.MaxImageDimension();
    if (pixels.width > limit || pixels.height > limit)
    {
        pixels = codec.Scale(pixels, limit);
    }
    return m_recognizer.Recognize(pixels);
}
}  // namespace clippy::capture
