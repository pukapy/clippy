#include "ClippyCore/Presentation/PopupPlacement.h"

#include <algorithm>
#include <cmath>

namespace clippy::presentation
{
namespace
{
int Scale(int logical, double scale) noexcept
{
    return static_cast<int>(std::lround(logical * scale));
}

/// std::clamp, except that an impossible range (low > high) resolves to low instead of being undefined.
int ClampOrLow(int value, int low, int high) noexcept
{
    return high < low ? low : std::clamp(value, low, high);
}
}  // namespace

// Works on any monitor and DPI: sizes are scaled, then clamped to the work area.
RECT PlacePopup(const PopupLayout& layout, const PopupSize& size)
{
    const RECT& work = layout.workArea;
    const int margin = Scale(size.margin, layout.scale);
    const int width = std::min(Scale(size.width, layout.scale), static_cast<int>(work.right - work.left) - 2 * margin);
    const int height =
        std::min(Scale(size.height, layout.scale), static_cast<int>(work.bottom - work.top) - 2 * margin);

    int left = 0;
    int top = 0;
    if (layout.mode == PopupAnchor::Tray)
    {
        left = ClampOrLow(layout.anchor.x - width / 2, work.left + margin, work.right - width - margin);
        const bool taskbarAtBottom = layout.anchor.y >= (work.top + work.bottom) / 2;
        top = taskbarAtBottom ? work.bottom - height - margin : work.top + margin;
    }
    else
    {
        left = work.left + (work.right - work.left - width) / 2;
        top = work.top + (work.bottom - work.top - height) * 2 / 5;
    }
    return RECT{ left, top, left + width, top + height };
}
}  // namespace clippy::presentation
