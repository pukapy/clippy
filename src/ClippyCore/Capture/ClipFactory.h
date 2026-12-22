#pragma once

#include "ClippyCore/Clipboard/ClipboardSnapshot.h"
#include "ClippyCore/Domain/Clip.h"

#include <optional>

namespace clippy::imaging
{
class ImageCodec;
}

namespace clippy::capture
{
/// Turns raw clipboard formats into a clip ready to store: classifies the snapshot, computes its content hash and
/// builds its preview, payloads and, for images, a thumbnail.
///
/// The classification rule: files win over text, and text wins over images. Copying cells in Excel puts both text
/// and a picture of the cells on the clipboard; the text is what the user wants.
class ClipFactory
{
public:
    /// Longest edge of an image clip's stored thumbnail, in pixels. Result rows show the thumbnail as a small
    /// tile, so the list never has to decode a full-size image.
    static constexpr std::uint32_t kThumbnailEdge = 256;

    /// codec must outlive the factory; Create uses it, so call Create on the codec's thread.
    explicit ClipFactory(imaging::ImageCodec& codec) noexcept;

    /// nullopt when the snapshot holds nothing worth keeping (e.g. an empty file list). Throws clippy::Error
    /// when an image cannot be decoded.
    [[nodiscard]] std::optional<NewClip> Create(const clipboard::ClipboardSnapshot& snapshot) const;

private:
    // One builder per kind; Create picks one by the classification rule.
    [[nodiscard]] std::optional<NewClip> CreateFiles(const clipboard::ClipboardSnapshot& snapshot) const;
    [[nodiscard]] NewClip CreateText(const clipboard::ClipboardSnapshot& snapshot) const;
    [[nodiscard]] NewClip CreateImage(const clipboard::ClipboardSnapshot& snapshot) const;

    imaging::ImageCodec& m_codec;
};
}  // namespace clippy::capture
