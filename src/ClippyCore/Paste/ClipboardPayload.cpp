#include "ClippyCore/Paste/ClipboardPayload.h"

#include "ClippyCore/Clipboard/ClipboardFormats.h"
#include "ClippyCore/Clipboard/FileDrop.h"
#include "ClippyCore/Foundation/Text.h"
#include "ClippyCore/Imaging/ImageCodec.h"

namespace clippy::paste
{
namespace
{
/// DROPEFFECT_COPY. Pasting files from the history never moves them.
constexpr DWORD kDropEffectCopy = 1;

std::vector<clipboard::ClipboardData> TextPayload(IClipRepository& clips, const ClipRecord& clip, bool plainText)
{
    std::vector<clipboard::ClipboardData> data;
    if (!plainText)
    {
        if (auto html = clips.LoadPayload(clip.id, payloads::kHtml))
        {
            data.push_back({ clipboard::formats::Html(), std::move(*html) });
        }
        if (auto rtf = clips.LoadPayload(clip.id, payloads::kRtf))
        {
            data.push_back({ clipboard::formats::Rtf(), std::move(*rtf) });
        }
    }
    data.push_back(clipboard::UnicodeText(clips.LoadText(clip.id)));
    return data;
}

std::vector<clipboard::ClipboardData> ImagePayload(IClipRepository& clips, const ClipRecord& clip,
                                                   imaging::ImageCodec& codec)
{
    auto png = clips.LoadPayload(clip.id, payloads::kPng);
    if (!png)
    {
        return {};
    }
    // CF_DIB for classic apps; Windows synthesizes CF_BITMAP and CF_DIBV5 from it.
    Bytes dib = codec.EncodeDib(codec.Decode(*png));
    return { { clipboard::formats::Png(), std::move(*png) }, { CF_DIB, std::move(dib) } };
}

std::vector<clipboard::ClipboardData> FilesPayload(IClipRepository& clips, const ClipRecord& clip, bool plainText)
{
    const std::wstring paths = clips.LoadText(clip.id);
    if (plainText)
    {
        return { clipboard::UnicodeText(paths) };
    }
    return {
        { CF_HDROP, clipboard::BuildFileDrop(text::SplitLines(paths)) },
        clipboard::DwordValue(clipboard::formats::PreferredDropEffect(), kDropEffectCopy),
        clipboard::UnicodeText(paths),
    };
}
}  // namespace

// Formats are offered richest first (HTML and RTF before plain text, PNG before the bitmap): apps that take the first
// format they understand then get the best one.
std::vector<clipboard::ClipboardData> BuildClipboardPayload(IClipRepository& clips, const ClipRecord& clip,
                                                            bool plainText, imaging::ImageCodec& codec)
{
    switch (clip.kind)
    {
    case ClipKind::Text:
        return TextPayload(clips, clip, plainText);
    case ClipKind::Image:
        return ImagePayload(clips, clip, codec);
    case ClipKind::Files:
        return FilesPayload(clips, clip, plainText);
    }
    return {};
}
}  // namespace clippy::paste
