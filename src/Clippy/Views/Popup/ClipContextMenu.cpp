#include "pch.h"
#include "Views/Popup/ClipContextMenu.h"

#include "ClippyCore/Presentation/Glyphs.h"

namespace clippy::views
{
namespace
{
namespace muxc = winrt::Microsoft::UI::Xaml::Controls;
namespace glyphs = presentation::glyphs;

muxc::MenuFlyoutItem Item(const std::wstring& text, const wchar_t* glyph, std::function<void()> action)
{
    muxc::FontIcon icon;
    icon.Glyph(glyph);

    muxc::MenuFlyoutItem item;
    item.Text(text);
    item.Icon(icon);
    item.Click([action = std::move(action)](auto&&, auto&&) { action(); });
    return item;
}

/// Appends a group of entries, with a separator before it unless it is the first group.
class MenuBuilder
{
public:
    explicit MenuBuilder(const muxc::MenuFlyout& menu) : m_items(menu.Items()) {}

    void Add(const std::wstring& text, const wchar_t* glyph, std::function<void()> action)
    {
        if (!action)
        {
            return;
        }
        if (m_groupStarting && m_items.Size() > 0)
        {
            m_items.Append(muxc::MenuFlyoutSeparator());
        }
        m_groupStarting = false;
        m_items.Append(Item(text, glyph, std::move(action)));
    }

    void NextGroup() noexcept { m_groupStarting = true; }

private:
    winrt::Windows::Foundation::Collections::IVector<muxc::MenuFlyoutItemBase> m_items;
    bool m_groupStarting = false;
};
}  // namespace

// Entries are grouped by what they do with the clip: use it, go where it points, keep or remove it, and stop recording
// its app. Separators only appear between groups that have entries.
muxc::MenuFlyout BuildClipContextMenu(bool pinned, ClipMenuActions actions)
{
    muxc::MenuFlyout menu;
    MenuBuilder builder(menu);
    builder.Add(L"Paste", glyphs::kClipboard, std::move(actions.paste));
    builder.Add(L"Paste as plain text", glyphs::kFont, std::move(actions.pastePlainText));
    builder.Add(L"Copy", glyphs::kCopy, std::move(actions.copy));

    builder.NextGroup();
    builder.Add(actions.openLabel, actions.openGlyph != nullptr ? actions.openGlyph : glyphs::kOpenInWindow,
                std::move(actions.open));
    builder.Add(L"Copy text in picture", glyphs::kDocument, std::move(actions.copyRecognizedText));

    builder.NextGroup();
    builder.Add(pinned ? L"Unpin" : L"Pin", pinned ? glyphs::kUnpin : glyphs::kPin, std::move(actions.togglePin));
    builder.Add(L"Delete", glyphs::kDelete, std::move(actions.remove));

    builder.NextGroup();
    builder.Add(L"Don't save clips from " + actions.appName, glyphs::kLock, std::move(actions.excludeApp));
    return menu;
}
}  // namespace clippy::views
