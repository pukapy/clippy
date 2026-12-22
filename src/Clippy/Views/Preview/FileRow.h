#pragma once

#include <cstdint>
#include <functional>
#include <string>

namespace clippy::views
{
/// One file of a file clip in the preview pane: its icon, name, folder and size, with buttons to show it in its
/// folder or open it. Clippy remembers where copied files are, never their content, and this row is how the user gets
/// back to them.
///
/// The row is built in code: the preview lists at most a few dozen files, and each row is updated once, when looking
/// the file up has finished.
///
/// UI thread only (it holds XAML elements).
class FileRow
{
public:
    /// What the row's buttons (and a double-click) do.
    struct Actions
    {
        std::function<void()> showInFolder;
        std::function<void()> open;
    };

    /// Shows the name and folder right away, with a generic icon until Update() brings the real one.
    FileRow(const std::wstring& path, Actions actions);

    /// The row, to add to a panel.
    [[nodiscard]] winrt::Microsoft::UI::Xaml::UIElement Element() const { return m_root; }

    /// What looking the file up found. icon may be null (no icon available).
    void Update(bool exists, std::int64_t sizeBytes, const winrt::Microsoft::UI::Xaml::Media::ImageSource& icon);

private:
    /// Set in the constructor.
    winrt::Microsoft::UI::Xaml::Controls::Grid m_root{ nullptr };

    winrt::Microsoft::UI::Xaml::Controls::FontIcon m_glyph;
    winrt::Microsoft::UI::Xaml::Controls::Image m_icon;
    winrt::Microsoft::UI::Xaml::Controls::TextBlock m_name;

    /// "Moved or deleted", shown when the file is gone.
    winrt::Microsoft::UI::Xaml::Controls::TextBlock m_warning;

    winrt::Microsoft::UI::Xaml::Controls::TextBlock m_detail;

    /// Set in the constructor.
    winrt::Microsoft::UI::Xaml::Controls::Button m_showButton{ nullptr };

    winrt::Microsoft::UI::Xaml::Controls::Button m_openButton{ nullptr };
    std::wstring m_folder;
};
}  // namespace clippy::views
