#include "pch.h"
#include "Views/Preview/FileRow.h"

#include "ClippyCore/Presentation/Formatting.h"
#include "ClippyCore/Presentation/Glyphs.h"

#include <filesystem>

namespace clippy::views
{
namespace
{
namespace mux = winrt::Microsoft::UI::Xaml;
namespace muxc = winrt::Microsoft::UI::Xaml::Controls;

/// Logical pixels. The 48 px shell icons stay sharp up to 150 % scaling.
constexpr double kIconSize = 32;

constexpr wchar_t kSeparator[] = L"  ·  ";

/// A style from App.xaml. The row is built in code, but its look comes from the File…Style styles there. That is what
/// keeps it in step with Clippy's theme setting: a ThemeResource inside a style resolves for the element it styles,
/// whereas a brush looked up in code resolves for Windows' theme, which may be the other one.
mux::Style AppStyle(const wchar_t* key)
{
    return mux::Application::Current().Resources().Lookup(winrt::box_value(key)).as<mux::Style>();
}

/// A small borderless icon button for the end of the row.
muxc::Button IconButton(const wchar_t* glyph, const wchar_t* label, std::function<void()> action)
{
    muxc::FontIcon icon;
    icon.Glyph(glyph);
    icon.FontSize(14);

    muxc::Button button;
    button.Content(icon);
    button.Padding(mux::ThicknessHelper::FromLengths(9, 7, 9, 7));
    button.Background(nullptr);
    button.BorderThickness(mux::ThicknessHelper::FromUniformLength(0));
    button.VerticalAlignment(mux::VerticalAlignment::Center);
    muxc::ToolTipService::SetToolTip(button, winrt::box_value(label));
    mux::Automation::AutomationProperties::SetName(button, label);
    button.Click([label, action = std::move(action)](auto&&, auto&&) {
        if (action)
        {
            log::Guard(label, action);
        }
    });
    return button;
}

/// A grid with the given column widths.
muxc::Grid GridWithColumns(std::initializer_list<mux::GridLength> widths)
{
    muxc::Grid grid;
    for (const mux::GridLength& width : widths)
    {
        muxc::ColumnDefinition column;
        column.Width(width);
        grid.ColumnDefinitions().Append(column);
    }
    return grid;
}
}  // namespace

FileRow::FileRow(const std::wstring& path, Actions actions)
{
    const std::filesystem::path file(path);
    const std::wstring name = file.filename().wstring();
    m_folder = file.parent_path().wstring();
    const mux::GridLength autoWidth = mux::GridLengthHelper::Auto();
    const mux::GridLength rest = mux::GridLengthHelper::FromValueAndType(1, mux::GridUnitType::Star);

    // Icon: a generic glyph until Update() brings the file's own icon.
    m_glyph.Glyph(file.has_extension() ? presentation::glyphs::kPage : presentation::glyphs::kFolder);
    m_glyph.Style(AppStyle(L"FilePlaceholderGlyphStyle"));
    m_icon.Width(kIconSize);
    m_icon.Height(kIconSize);
    muxc::Grid iconHost;
    iconHost.Width(kIconSize);
    iconHost.Height(kIconSize);
    iconHost.VerticalAlignment(mux::VerticalAlignment::Center);
    iconHost.Children().Append(m_glyph);
    iconHost.Children().Append(m_icon);

    // Name over "folder · size", or over "Moved or deleted · folder" once Update() finds the file gone.
    m_name.Text(name.empty() ? path : name);
    m_name.Style(AppStyle(L"FileNameTextStyle"));
    m_warning.Text(L"Moved or deleted");
    m_warning.Style(AppStyle(L"FileWarningTextStyle"));
    m_warning.Visibility(mux::Visibility::Collapsed);
    m_detail.Text(m_folder);
    m_detail.Style(AppStyle(L"FileDetailTextStyle"));
    muxc::Grid detailLine = GridWithColumns({ autoWidth, rest });
    muxc::Grid::SetColumn(m_detail, 1);
    detailLine.Children().Append(m_warning);
    detailLine.Children().Append(m_detail);

    muxc::StackPanel labels;
    labels.Spacing(1);
    labels.VerticalAlignment(mux::VerticalAlignment::Center);
    labels.Children().Append(m_name);
    labels.Children().Append(detailLine);

    m_showButton = IconButton(presentation::glyphs::kFolderOpen, L"Show in folder", actions.showInFolder);
    m_openButton = IconButton(presentation::glyphs::kOpenInWindow, L"Open", actions.open);
    muxc::StackPanel buttons;
    buttons.Orientation(muxc::Orientation::Horizontal);
    buttons.Children().Append(m_showButton);
    buttons.Children().Append(m_openButton);

    m_root = GridWithColumns({ autoWidth, rest, autoWidth });
    m_root.ColumnSpacing(12);
    m_root.Padding(mux::ThicknessHelper::FromLengths(4, 2, 0, 2));
    m_root.Background(mux::Media::SolidColorBrush(winrt::Microsoft::UI::Colors::Transparent()));  // hit-testable
    muxc::Grid::SetColumn(labels, 1);
    muxc::Grid::SetColumn(buttons, 2);
    m_root.Children().Append(iconHost);
    m_root.Children().Append(labels);
    m_root.Children().Append(buttons);
    m_root.DoubleTapped([open = actions.open](auto&&, auto&&) {
        if (open)
        {
            log::Guard(L"Open", open);
        }
    });
}

void FileRow::Update(bool exists, std::int64_t sizeBytes, const mux::Media::ImageSource& icon)
{
    if (icon)
    {
        m_icon.Source(icon);
        m_glyph.Visibility(mux::Visibility::Collapsed);
    }
    if (!exists)
    {
        m_name.Opacity(0.6);
        m_icon.Opacity(0.6);
        m_warning.Visibility(mux::Visibility::Visible);
        m_detail.Text(kSeparator + m_folder);
        muxc::ToolTipService::SetToolTip(m_showButton, winrt::box_value(L"Open the nearest folder that's left"));
        m_openButton.IsEnabled(false);
        return;
    }
    if (sizeBytes > 0)
    {
        m_detail.Text(m_folder + kSeparator + presentation::FormatByteSize(sizeBytes));
    }
}
}  // namespace clippy::views
