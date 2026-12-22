#include "SampleImages.h"

#include "ClippyCore/Foundation/Error.h"

#include <initializer_list>
#include <string_view>
#include <vector>

#pragma comment(lib, "msimg32.lib")  // GradientFill

namespace clippyctl
{
namespace
{
/// A 32-bit, top-down GDI drawing surface. GDI leaves the alpha channel at zero, so Pixels() makes every
/// pixel opaque.
class Canvas
{
public:
    Canvas(int width, int height, COLORREF background) : m_width(width), m_height(height)
    {
        BITMAPINFO info{};
        info.bmiHeader.biSize = sizeof(info.bmiHeader);
        info.bmiHeader.biWidth = width;
        info.bmiHeader.biHeight = -height;  // negative: rows top-down, like imaging::Pixels
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;

        m_dc = CreateCompatibleDC(nullptr);
        m_bitmap = m_dc ? CreateDIBSection(m_dc, &info, DIB_RGB_COLORS, &m_bits, nullptr, 0) : nullptr;
        if (m_bitmap == nullptr)
        {
            if (m_dc != nullptr)
            {
                DeleteDC(m_dc);
            }
            throw clippy::Error("Create a drawing surface for a sample picture");
        }
        m_previousBitmap = SelectObject(m_dc, m_bitmap);
        SetBkMode(m_dc, TRANSPARENT);
        Fill({ 0, 0, width, height }, background);
    }

    ~Canvas()
    {
        SelectObject(m_dc, m_previousBitmap);
        DeleteObject(m_bitmap);
        DeleteDC(m_dc);
    }

    Canvas(const Canvas&) = delete;
    Canvas& operator=(const Canvas&) = delete;

    void Fill(RECT area, COLORREF color)
    {
        const HBRUSH brush = CreateSolidBrush(color);
        FillRect(m_dc, &area, brush);
        DeleteObject(brush);
    }

    /// A filled rectangle with rounded corners and a one-pixel border.
    void Card(RECT area, int radius, COLORREF fill, COLORREF border)
    {
        const HBRUSH brush = CreateSolidBrush(fill);
        const HPEN pen = CreatePen(PS_SOLID, 1, border);
        const HGDIOBJ previousBrush = SelectObject(m_dc, brush);
        const HGDIOBJ previousPen = SelectObject(m_dc, pen);
        RoundRect(m_dc, area.left, area.top, area.right, area.bottom, radius, radius);
        SelectObject(m_dc, previousPen);
        SelectObject(m_dc, previousBrush);
        DeleteObject(pen);
        DeleteObject(brush);
    }

    /// One line of text with its top-left corner at (x, y), drawn with grayscale antialiasing rather than ClearType:
    /// color fringes look wrong once the picture is scaled, and plain antialiased text is what screenshots of most
    /// apps contain.
    void Write(int x, int y, std::wstring_view text, int pixelHeight, COLORREF color, int weight = FW_NORMAL)
    {
        const HFONT font =
            CreateFontW(-pixelHeight, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                        CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        const HGDIOBJ previousFont = SelectObject(m_dc, font);
        SetTextColor(m_dc, color);
        TextOutW(m_dc, x, y, text.data(), static_cast<int>(text.size()));
        SelectObject(m_dc, previousFont);
        DeleteObject(font);
    }

    /// A horizontal line, one pixel high.
    void Rule(int left, int right, int y, COLORREF color) { Fill({ left, y, right, y + 1 }, color); }

    void VerticalGradient(RECT area, COLORREF top, COLORREF bottom)
    {
        TRIVERTEX vertices[2] = {
            { area.left, area.top, Channel(GetRValue(top)), Channel(GetGValue(top)), Channel(GetBValue(top)), 0 },
            { area.right, area.bottom, Channel(GetRValue(bottom)), Channel(GetGValue(bottom)),
              Channel(GetBValue(bottom)), 0 },
        };
        GRADIENT_RECT rectangle{ 0, 1 };
        GradientFill(m_dc, vertices, 2, &rectangle, 1, GRADIENT_FILL_RECT_V);
    }

    void Disc(int centerX, int centerY, int radius, COLORREF color)
    {
        WithFill(color, [&] { Ellipse(m_dc, centerX - radius, centerY - radius, centerX + radius, centerY + radius); });
    }

    void Shape(std::initializer_list<POINT> corners, COLORREF color)
    {
        const std::vector<POINT> points(corners);
        WithFill(color, [&] { Polygon(m_dc, points.data(), static_cast<int>(points.size())); });
    }

    [[nodiscard]] clippy::imaging::Pixels Pixels() const
    {
        GdiFlush();  // GDI may batch drawing calls; make sure they all reached the bits
        clippy::imaging::Pixels pixels{ static_cast<std::uint32_t>(m_width), static_cast<std::uint32_t>(m_height), {} };
        const auto* bits = static_cast<const std::uint8_t*>(m_bits);
        pixels.bgra.assign(bits, bits + static_cast<std::size_t>(m_width) * m_height * 4);
        for (std::size_t alpha = 3; alpha < pixels.bgra.size(); alpha += 4)
        {
            pixels.bgra[alpha] = 0xFF;
        }
        return pixels;
    }

private:
    /// TRIVERTEX channels are 16-bit.
    static COLOR16 Channel(BYTE value) noexcept { return static_cast<COLOR16>(value << 8); }

    /// Runs draw with a solid brush and no outline selected.
    template <typename Draw>
    void WithFill(COLORREF color, Draw draw)
    {
        const HBRUSH brush = CreateSolidBrush(color);
        const HGDIOBJ previousBrush = SelectObject(m_dc, brush);
        const HGDIOBJ previousPen = SelectObject(m_dc, GetStockObject(NULL_PEN));
        draw();
        SelectObject(m_dc, previousPen);
        SelectObject(m_dc, previousBrush);
        DeleteObject(brush);
    }

    int m_width;
    int m_height;
    HDC m_dc = nullptr;
    HBITMAP m_bitmap = nullptr;
    HGDIOBJ m_previousBitmap = nullptr;
    void* m_bits = nullptr;
};

constexpr COLORREF kInk = RGB(0x1F, 0x1F, 0x1F);
constexpr COLORREF kMuted = RGB(0x61, 0x61, 0x61);
constexpr COLORREF kLine = RGB(0xE5, 0xE5, 0xE5);
constexpr COLORREF kViolet = RGB(0x8B, 0x5C, 0xF6);
constexpr COLORREF kBlue = RGB(0x3B, 0x82, 0xF6);
}  // namespace

clippy::imaging::Pixels DrawReviewScreenshot()
{
    Canvas canvas(1100, 680, RGB(0xF3, 0xF3, 0xF3));
    canvas.Card({ 40, 40, 1060, 640 }, 16, RGB(0xFF, 0xFF, 0xFF), kLine);
    canvas.Write(76, 70, L"Quarterly Business Review", 30, kInk, FW_SEMIBOLD);
    canvas.Write(76, 112, L"Third quarter 2026, prepared for the leadership sync", 17, kMuted);

    struct Figure
    {
        std::wstring_view label;
        std::wstring_view value;
        std::wstring_view change;
    };
    constexpr Figure kFigures[] = {
        { L"Revenue", L"$4.2M", L"+18% year over year" },
        { L"Active users", L"2.4M", L"+9% since June" },
        { L"Churn", L"1.8%", L"down 0.4 points" },
    };
    int left = 76;
    for (const Figure& figure : kFigures)
    {
        canvas.Card({ left, 160, left + 296, 276 }, 12, RGB(0xFA, 0xFA, 0xFA), kLine);
        canvas.Write(left + 20, 176, figure.label, 16, kMuted);
        canvas.Write(left + 20, 200, figure.value, 34, kInk, FW_SEMIBOLD);
        canvas.Write(left + 20, 246, figure.change, 15, kViolet);
        left += 320;
    }

    constexpr std::wstring_view kMonths[] = { L"Jan", L"Feb", L"Mar", L"Apr", L"May", L"Jun", L"Jul", L"Aug", L"Sep" };
    constexpr int kHeights[] = { 90, 110, 104, 132, 150, 141, 168, 186, 214 };
    canvas.Rule(76, 1024, 540, kLine);
    for (int month = 0; month < 9; ++month)
    {
        const int x = 96 + month * 102;
        canvas.Fill({ x, 540 - kHeights[month], x + 56, 540 }, month == 8 ? kViolet : kBlue);
        canvas.Write(x + 12, 550, kMonths[month], 15, kMuted);
    }
    canvas.Write(76, 590, L"Revenue grew 18% year over year, driven by the new team plan.", 18, kInk);
    return canvas.Pixels();
}

clippy::imaging::Pixels DrawInvoice()
{
    Canvas canvas(720, 900, RGB(0xFF, 0xFF, 0xFF));
    canvas.Fill({ 0, 0, 720, 10 }, kViolet);
    canvas.Write(56, 56, L"INVOICE", 44, kInk, FW_BOLD);
    canvas.Write(56, 116, L"No. 4821  ·  December 12, 2026", 18, kMuted);

    canvas.Write(56, 176, L"From", 15, kMuted);
    canvas.Write(56, 198, L"Contoso Design Studio", 19, kInk, FW_SEMIBOLD);
    canvas.Write(56, 226, L"1 Market Street, Seattle, WA", 17, kInk);
    canvas.Write(380, 176, L"Billed to", 15, kMuted);
    canvas.Write(380, 198, L"Fabrikam, Inc.", 19, kInk, FW_SEMIBOLD);
    canvas.Write(380, 226, L"200 Pine Avenue, Portland, OR", 17, kInk);

    canvas.Write(56, 300, L"Description", 15, kMuted);
    canvas.Write(470, 300, L"Hours", 15, kMuted);
    canvas.Write(580, 300, L"Amount", 15, kMuted);
    canvas.Rule(56, 664, 326, kLine);

    struct Item
    {
        std::wstring_view description;
        std::wstring_view hours;
        std::wstring_view amount;
    };
    constexpr Item kItems[] = {
        { L"Design review", L"8", L"$960.00" },
        { L"Prototype build", L"3", L"$270.00" },
        { L"Hosting, December", L"-", L"$54.00" },
    };
    int y = 344;
    for (const Item& item : kItems)
    {
        canvas.Write(56, y, item.description, 18, kInk);
        canvas.Write(478, y, item.hours, 18, kInk);
        canvas.Write(580, y, item.amount, 18, kInk);
        y += 44;
    }
    canvas.Rule(56, 664, y + 8, kLine);
    canvas.Write(400, y + 28, L"Total due", 20, kInk, FW_SEMIBOLD);
    canvas.Write(560, y + 24, L"$1,284.00", 26, kInk, FW_BOLD);
    canvas.Write(56, 820, L"Payment within 30 days. Thank you for your business.", 16, kMuted);
    return canvas.Pixels();
}

clippy::imaging::Pixels DrawLandscape()
{
    Canvas canvas(1280, 720, RGB(0, 0, 0));
    canvas.VerticalGradient({ 0, 0, 1280, 300 }, RGB(0x1E, 0x1B, 0x4B), RGB(0x7C, 0x3A, 0xED));
    canvas.VerticalGradient({ 0, 300, 1280, 520 }, RGB(0x7C, 0x3A, 0xED), RGB(0xF9, 0x73, 0x16));
    canvas.Fill({ 0, 520, 1280, 720 }, RGB(0xF9, 0x73, 0x16));
    canvas.Disc(880, 470, 74, RGB(0xFD, 0xBA, 0x74));
    canvas.Shape({ { 0, 720 },
                   { 0, 430 },
                   { 210, 300 },
                   { 380, 420 },
                   { 560, 270 },
                   { 760, 410 },
                   { 960, 330 },
                   { 1140, 440 },
                   { 1280, 380 },
                   { 1280, 720 } },
                 RGB(0x4C, 0x1D, 0x95));
    canvas.Shape({ { 0, 720 },
                   { 0, 560 },
                   { 260, 470 },
                   { 470, 560 },
                   { 700, 450 },
                   { 930, 570 },
                   { 1120, 500 },
                   { 1280, 560 },
                   { 1280, 720 } },
                 RGB(0x2E, 0x10, 0x65));
    return canvas.Pixels();
}
}  // namespace clippyctl
