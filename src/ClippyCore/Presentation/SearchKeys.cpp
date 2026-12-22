#include "ClippyCore/Presentation/SearchKeys.h"

#include <windows.h>

namespace clippy::presentation
{
SearchCommand MapSearchKey(const SearchKeyPress& press) noexcept
{
    switch (press.key)
    {
    case VK_UP:
        return SearchCommand::SelectPrevious;
    case VK_DOWN:
        return SearchCommand::SelectNext;
    case VK_PRIOR:
        return SearchCommand::PageUp;
    case VK_NEXT:
        return SearchCommand::PageDown;
    case VK_RETURN:
        if (press.control)
        {
            return SearchCommand::CopyOnly;
        }
        return press.shift ? SearchCommand::PastePlainText : SearchCommand::Paste;
    case VK_TAB:
        return press.shift ? SearchCommand::PreviousFilter : SearchCommand::NextFilter;
    case VK_ESCAPE:
        return press.queryEmpty ? SearchCommand::Close : SearchCommand::ClearQuery;
    case VK_DELETE:
        return press.caretAtEnd ? SearchCommand::Delete : SearchCommand::None;
    case 'O':
        return press.control ? SearchCommand::Open : SearchCommand::None;
    case 'P':
        return press.control ? SearchCommand::TogglePin : SearchCommand::None;
    case VK_OEM_COMMA:
        return press.control ? SearchCommand::ShowSettings : SearchCommand::None;
    default:
        return SearchCommand::None;
    }
}
}  // namespace clippy::presentation
