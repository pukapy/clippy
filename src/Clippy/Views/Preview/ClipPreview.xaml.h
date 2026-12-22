#pragma once

#include "ClipPreview.g.h"

#include "Views/Preview/FileRow.h"

#include "ClippyCore/Domain/IClipRepository.h"
#include "ClippyCore/Foundation/Revocable.h"
#include "ClippyCore/Presentation/ClipSummary.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace winrt::Clippy::implementation
{
/// The preview pane on the right of the popup: shows the selected clip's full content and its details. It:
/// - loads the content from the history (text synchronously; images asynchronously, since a screenshot can be
///   several megabytes);
/// - picks the presentation: large headline text, body text, monospaced code, a color swatch, an image at its
///   natural size, or a list of files with ways to get back to them;
/// - fills in the details table (source, time, size, copy count, and the text found in a picture).
///
/// UI thread only. Asynchronous work (image loads, file lookups) that finishes after the selection moved on is
/// discarded.
struct ClipPreview : ClipPreviewT<ClipPreview>
{
    ClipPreview() = default;

    /// Runs after the XAML is loaded (C++/WinRT calls it right after construction).
    void InitializeComponent();

    /// Where content is loaded from, and what "Copy text" does with the text found in a picture. Must be called
    /// before Show(). Image loads use clips from the thread pool, so the owner revokes it before destroying the
    /// repository.
    void Attach(std::shared_ptr<clippy::Revocable<clippy::IClipRepository>> clips,
                std::function<void(std::wstring)> copyText);

    /// Shows clip, described by summary (the same summary its result row uses). Images and file details appear
    /// asynchronously.
    void Show(const clippy::ClipRecord& clip, const clippy::presentation::ClipSummary& summary);

    /// Empties the pane (no selection). Work still in flight is discarded.
    void Clear();

    void OnCopyTextClicked(const Windows::Foundation::IInspectable&, const Microsoft::UI::Xaml::RoutedEventArgs&);

private:
    /// Which content area is visible; exactly one at a time.
    enum class Pane
    {
        None,
        Text,
        Image,
        Files,
        Color,
    };

    void ShowPane(Pane pane);
    void ShowText(std::wstring text);
    void ShowColor(std::uint32_t argb, const std::wstring& text);
    void ShowFiles(const std::vector<std::wstring>& paths);
    void ShowRecognizedText(const clippy::ClipRecord& clip);
    winrt::fire_and_forget ShowImage(clippy::ClipRecord clip, std::uint64_t generation);

    /// Looks the listed files up off the UI thread (a network share can take seconds), then updates their rows
    /// and the details. total is the clip's whole file count, which may exceed the listed ones.
    winrt::fire_and_forget InspectFiles(std::vector<std::wstring> paths, std::size_t total, std::uint64_t generation);

    /// copiedLabel names the moment the clip was taken: "Copied", or "Cut" for files that were cut.
    void ShowDetails(const clippy::ClipRecord& clip, const std::wstring& content,
                     const wchar_t* copiedLabel = L"Copied");

    /// The clip's text (or file list, one path per line); empty if it can't be read. The failure is logged.
    [[nodiscard]] std::wstring LoadText(clippy::ClipId id, std::wstring_view operation);

    /// Whether the clip's files were cut rather than copied.
    [[nodiscard]] bool WereCut(clippy::ClipId id);

    std::shared_ptr<clippy::Revocable<clippy::IClipRepository>> m_clips;
    std::function<void(std::wstring)> m_copyText;

    /// Incremented by every Show(); late asynchronous work compares against it.
    std::uint64_t m_generation = 0;

    std::vector<clippy::views::FileRow> m_fileRows;

    /// All the text found in the picture on show, for "Copy text".
    std::wstring m_recognizedText;

    Microsoft::UI::Xaml::Media::FontFamily m_bodyFont{ nullptr };
    Microsoft::UI::Xaml::Media::FontFamily m_codeFont{ nullptr };
};
}  // namespace winrt::Clippy::implementation

namespace winrt::Clippy::factory_implementation
{
struct ClipPreview : ClipPreviewT<ClipPreview, implementation::ClipPreview>
{
};
}  // namespace winrt::Clippy::factory_implementation
