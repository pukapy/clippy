#include "ClippyCore/Capture/ClipFactory.h"

#include "ClippyCore/Clipboard/FileDrop.h"
#include "ClippyCore/Domain/ContentDetection.h"
#include "ClippyCore/Foundation/Text.h"
#include "ClippyCore/Imaging/ImageCodec.h"
#include "ClippyCore/Security/Sha256.h"

#include <format>

namespace clippy::capture
{
namespace
{
// Each content hash starts with a kind tag, so a file list and a text with the same characters never collide.
constexpr std::string_view kTextHashTag = "text";
constexpr std::string_view kFilesHashTag = "files";
constexpr std::string_view kImageHashTag = "image";

std::int64_t TotalSize(const NewClip& clip)
{
    std::int64_t size = static_cast<std::int64_t>(clip.text.size() * sizeof(wchar_t));
    for (const ClipPayload& payload : clip.payloads)
    {
        size += static_cast<std::int64_t>(payload.data.size());
    }
    return size;
}
}  // namespace

ClipFactory::ClipFactory(imaging::ImageCodec& codec) noexcept : m_codec(codec)
{
}

std::optional<NewClip> ClipFactory::Create(const clipboard::ClipboardSnapshot& snapshot) const
{
    if (snapshot.fileDrop)
    {
        return CreateFiles(snapshot);
    }
    if (snapshot.text)
    {
        return CreateText(snapshot);
    }
    if (snapshot.png || snapshot.dib)
    {
        return CreateImage(snapshot);
    }
    return std::nullopt;
}

std::optional<NewClip> ClipFactory::CreateFiles(const clipboard::ClipboardSnapshot& snapshot) const
{
    const std::vector<std::wstring> paths = clipboard::ParseFileDrop(*snapshot.fileDrop);
    if (paths.empty())
    {
        return std::nullopt;
    }

    NewClip clip;
    clip.kind = ClipKind::Files;
    clip.source = snapshot.source;
    clip.text = text::Join(paths, L"\n");
    clip.preview = MakeFilesPreview(paths);
    clip.contentHash = security::Sha256().Update(kFilesHashTag).Update(std::wstring_view(clip.text)).Finish();
    clip.payloads.push_back({ std::string(payloads::kFileDrop), clipboard::BuildFileDrop(paths) });

    // Always stored, so copying the same files again replaces an earlier "cut".
    constexpr DWORD kDropEffectCopy = 1;
    const DWORD effect = snapshot.dropEffect.value_or(kDropEffectCopy);
    const auto* effectBytes = reinterpret_cast<const std::uint8_t*>(&effect);
    clip.payloads.push_back(
        { std::string(payloads::kFileDropEffect), Bytes(effectBytes, effectBytes + sizeof(effect)) });

    clip.sizeBytes = TotalSize(clip);
    return clip;
}

NewClip ClipFactory::CreateText(const clipboard::ClipboardSnapshot& snapshot) const
{
    NewClip clip;
    clip.kind = ClipKind::Text;
    clip.source = snapshot.source;
    clip.text = *snapshot.text;
    clip.preview = MakePreview(clip.text);
    clip.contentHash = security::Sha256().Update(kTextHashTag).Update(std::wstring_view(clip.text)).Finish();
    if (snapshot.html)
    {
        clip.payloads.push_back({ std::string(payloads::kHtml), *snapshot.html });
    }
    if (snapshot.rtf)
    {
        clip.payloads.push_back({ std::string(payloads::kRtf), *snapshot.rtf });
    }
    clip.sizeBytes = TotalSize(clip);
    return clip;
}

NewClip ClipFactory::CreateImage(const clipboard::ClipboardSnapshot& snapshot) const
{
    const imaging::Pixels pixels = snapshot.png ? m_codec.Decode(*snapshot.png) : m_codec.DecodeDib(*snapshot.dib);

    NewClip clip;
    clip.kind = ClipKind::Image;
    clip.source = snapshot.source;
    clip.width = static_cast<int>(pixels.width);
    clip.height = static_cast<int>(pixels.height);
    clip.preview = std::format(L"Image {} \u00D7 {}", pixels.width, pixels.height);

    // Hash the pixels, not the encoding: the same picture copied as PNG or as a bitmap is the same clip.
    clip.contentHash = security::Sha256()
                           .Update(kImageHashTag)
                           .UpdateValue(pixels.width)
                           .UpdateValue(pixels.height)
                           .Update(std::span<const std::uint8_t>(pixels.bgra))
                           .Finish();

    clip.payloads.push_back({ std::string(payloads::kPng), snapshot.png ? *snapshot.png : m_codec.EncodePng(pixels) });
    clip.payloads.push_back({ std::string(payloads::kThumbnail), m_codec.EncodeThumbnail(pixels, kThumbnailEdge) });
    clip.sizeBytes = TotalSize(clip);
    return clip;
}
}  // namespace clippy::capture
