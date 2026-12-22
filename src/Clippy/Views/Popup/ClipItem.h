#pragma once

#include "ClipItem.g.h"

#include "ClippyCore/Domain/Clip.h"
#include "ClippyCore/Presentation/ClipSummary.h"

namespace winrt::Clippy::implementation
{
/// View model of one result row, created by the popup for every search result.
///
/// What a row says is decided by presentation::Summarize (pure and unit-tested). This class only adapts that summary
/// to XAML: brushes, image sources, and change notifications for the parts that arrive later (the app icon or
/// thumbnail once decoded, the pin when toggled).
///
/// UI thread only (it holds XAML objects).
struct ClipItem : ClipItemT<ClipItem>
{
    /// summary is what presentation::Summarize says about record; the row shows exactly that.
    ClipItem(clippy::ClipRecord record, clippy::presentation::ClipSummary summary);

    // Bound properties (ClipItem.idl)
    [[nodiscard]] std::int64_t Id() const noexcept { return m_record.id; }
    [[nodiscard]] hstring Title() const { return m_title; }
    [[nodiscard]] hstring Subtitle() const { return m_subtitle; }
    [[nodiscard]] hstring Glyph() const { return m_glyph; }
    [[nodiscard]] bool ShowGlyph() const noexcept { return !m_icon && !m_tileBrush; }
    [[nodiscard]] bool ShowIcon() const noexcept { return m_icon != nullptr; }
    [[nodiscard]] Microsoft::UI::Xaml::Media::ImageSource Icon() const { return m_icon; }
    [[nodiscard]] Microsoft::UI::Xaml::Media::Brush TileBrush() const { return m_tileBrush; }
    [[nodiscard]] bool IsPinned() const noexcept { return m_record.pinned; }
    [[nodiscard]] hstring AccessibleName() const { return m_accessibleName; }

    // Updates; each raises PropertyChanged
    void SetIcon(const Microsoft::UI::Xaml::Media::ImageSource& icon);
    void SetTileBrush(const Microsoft::UI::Xaml::Media::Brush& brush);
    void SetPinned(bool pinned);

    // INotifyPropertyChanged
    winrt::event_token PropertyChanged(const Microsoft::UI::Xaml::Data::PropertyChangedEventHandler& handler);
    void PropertyChanged(const winrt::event_token& token) noexcept;

    // For the popup's code-behind
    [[nodiscard]] const clippy::ClipRecord& Record() const noexcept { return m_record; }
    [[nodiscard]] const clippy::presentation::ClipSummary& Summary() const noexcept { return m_summary; }

    /// True the first time it is called: the icon or thumbnail is loaded once, when the row first scrolls into view.
    [[nodiscard]] bool BeginLoadingVisuals() noexcept { return !std::exchange(m_visualsRequested, true); }

private:
    void Raise(const wchar_t* propertyName);

    clippy::ClipRecord m_record;
    clippy::presentation::ClipSummary m_summary;
    hstring m_title;
    hstring m_subtitle;
    hstring m_glyph;
    hstring m_accessibleName;
    Microsoft::UI::Xaml::Media::ImageSource m_icon{ nullptr };
    Microsoft::UI::Xaml::Media::Brush m_tileBrush{ nullptr };
    bool m_visualsRequested = false;
    winrt::event<Microsoft::UI::Xaml::Data::PropertyChangedEventHandler> m_propertyChanged;
};
}  // namespace winrt::Clippy::implementation
