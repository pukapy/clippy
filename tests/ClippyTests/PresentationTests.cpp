#include "TestSupport.h"

#include "ClippyCore/Clipboard/FileDrop.h"
#include "ClippyCore/Domain/ContentDetection.h"
#include "ClippyCore/Foundation/Text.h"
#include "ClippyCore/Presentation/ClipSummary.h"
#include "ClippyCore/Presentation/Formatting.h"
#include "ClippyCore/Presentation/LockMessages.h"
#include "ClippyCore/Presentation/PopupPlacement.h"
#include "ClippyCore/Presentation/SearchKeys.h"
#include "ClippyCore/Presentation/SettingsChoices.h"

#include <algorithm>

#include <doctest/doctest.h>

using namespace clippy;
using namespace clippy::presentation;

namespace
{
/// A fixed "now" keeps the tests deterministic.
constexpr UnixMillis kNow = 1'800'000'000'000;

/// A clip copied in Google Chrome and last used four minutes before kNow. Its text is as long as its preview
/// unless textBytes says otherwise; sizeBytes adds some HTML on top, as when copying from a web page.
ClipRecord Record(ClipKind kind, std::wstring preview, std::optional<std::int64_t> textBytes = std::nullopt)
{
    ClipRecord record;
    record.kind = kind;
    record.textBytes = textBytes.value_or(static_cast<std::int64_t>(text::ToUtf8(preview).size()));
    record.sizeBytes = record.textBytes + 400;
    record.preview = std::move(preview);
    record.lastUsedAt = kNow - UnixMillis{ 4 } * 60 * 1000;
    record.source.appName = L"Google Chrome";
    return record;
}
}  // namespace

TEST_SUITE("content detection")
{
TEST_CASE("previews put the text on one line, collapse whitespace and cut long text")
{
    CHECK(MakePreview(L"\r\n\r\n   hello \t  world  \r\nsecond line\r\n") == L"hello world second line");
    CHECK(MakePreview(L"{\n  \"name\": \"clippy\"\n}") == L"{ \"name\": \"clippy\" }");
    CHECK(MakePreview(std::wstring(500, L'a'), 10) == L"aaaaaaaaaa\u2026");
    CHECK(MakePreview(L"exactly10!", 10) == L"exactly10!");
}

TEST_CASE("a preview never cuts a character in half")
{
    // U+1F600 takes two UTF-16 units; the cut at 10 units would fall between them.
    CHECK(MakePreview(std::wstring(9, L'a') + L"\U0001F600\U0001F600", 10) == L"aaaaaaaaa\u2026");
}

TEST_CASE("file previews name the first file and count the rest")
{
    const std::vector<std::wstring> several = { L"C:\\work\\report.pdf", L"C:\\a.txt", L"C:\\b.txt" };
    CHECK(MakeFilesPreview(several) == L"report.pdf + 2 more");
    CHECK(IsMultiFilePreview(MakeFilesPreview(several)));

    const std::vector<std::wstring> one = { L"C:\\notes more" };
    CHECK(MakeFilesPreview(one) == L"notes more");
    CHECK_FALSE(IsMultiFilePreview(MakeFilesPreview(one)));
    CHECK(MakeFilesPreview(std::vector<std::wstring>{ L"C:\\" }) == L"C:\\");
}

TEST_CASE("links, colors and code are recognized")
{
    CHECK(LooksLikeUrl(L"  https://example.com/a?b=c  "));
    CHECK(LooksLikeUrl(L"file:///C:/Users/me/picture.png"));
    CHECK_FALSE(LooksLikeUrl(L"https://example.com and more"));
    CHECK(TryParseHexColor(L"#ff8800") == 0xFFFF8800u);
    CHECK(TryParseHexColor(L"#abc") == 0xFFAABBCCu);
    CHECK(TryParseHexColor(L"#11223380") == 0x80112233u);
    CHECK_FALSE(TryParseHexColor(L"#ggg").has_value());
    CHECK(LooksLikeCode(L"int main() {\n    return 0;\n}"));
    CHECK_FALSE(LooksLikeCode(L"Dear team,\nthanks for the update."));
}

TEST_CASE("text helpers")
{
    CHECK(text::SplitLines(L"a\r\nb\n\nc") == std::vector<std::wstring>{ L"a", L"b", L"c" });
    CHECK(text::SplitWords(L"  one two\tthree ") == std::vector<std::wstring>{ L"one", L"two", L"three" });
    CHECK(text::Trim(L"  padded \t") == L"padded");
    CHECK(text::ToUtf16(text::ToUtf8(L"Ünïcödé ✓")) == L"Ünïcödé ✓");
}

TEST_CASE("file lists survive the CF_HDROP round trip")
{
    const std::vector<std::wstring> paths = { L"C:\\work\\report.pdf", L"D:\\photos\\holiday 2026.jpg" };
    CHECK(clipboard::ParseFileDrop(clipboard::BuildFileDrop(paths)) == paths);
}
}  // TEST_SUITE("content detection")

TEST_SUITE("presentation")
{
TEST_CASE("list rows say what the clip is, where it came from and when")
{
    const ClipSummary link = Summarize(Record(ClipKind::Text, L"https://github.com"), kNow);
    CHECK(link.isLink);
    CHECK(link.subtitle == L"Link  \u00B7  Google Chrome  \u00B7  4m");

    // Copied from a web page, so it came with HTML: still a color.
    const ClipSummary color = Summarize(Record(ClipKind::Text, L"#8B5CF6"), kNow);
    CHECK(color.swatch == 0xFF8B5CF6u);
    CHECK(color.subtitle.starts_with(L"Color"));

    // Only the first line looks like a color; the text goes on.
    const ClipSummary palette = Summarize(Record(ClipKind::Text, L"#8B5CF6", 400), kNow);
    CHECK_FALSE(palette.swatch.has_value());

    CHECK(Summarize(Record(ClipKind::Files, L"report.pdf + 2 more"), kNow).subtitle.starts_with(L"Files"));
    CHECK(Summarize(Record(ClipKind::Files, L"notes more"), kNow).subtitle.starts_with(L"File  "));

    ClipRecord image = Record(ClipKind::Image, L"Image 1920 × 1080");
    image.width = 1920;
    image.height = 1080;
    const ClipSummary imageRow = Summarize(image, kNow);
    CHECK(imageRow.title == L"Image");
    CHECK(imageRow.subtitle.starts_with(L"1920 \u00D7 1080"));
}

TEST_CASE("details describe the content")
{
    CHECK(DescribeText(L"one\ntwo", false) == L"7 characters  \u00B7  2 lines");
    CHECK(DescribeText(L"\U0001F44D", false) == L"1 character");
    CHECK(DescribeCopies(1) == L"Once");
    CHECK(DescribeCopies(1234) == L"1,234 times");
    CHECK(DescribeFiles(3) == L"3 files");
    CHECK(DescribeSource(ClipSource{ L"chrome.exe", L"", L"Google Chrome", L"Inbox" }) ==
          L"Google Chrome  \u2014  Inbox");
}

TEST_CASE("pictures are titled by the text found in them")
{
    ClipRecord picture = Record(ClipKind::Image, L"Image 1100 × 680");
    CHECK(Summarize(picture, kNow).title == L"Image");
    picture.recognizedText = L"Quarterly Business Review\nThird quarter 2026";
    CHECK(Summarize(picture, kNow).title == L"Quarterly Business Review Third quarter 2026");
}

TEST_CASE("colors, files and links are described")
{
    CHECK(DescribeColor(0xFF8B5CF6u) == L"RGB 139, 92, 246");
    CHECK(DescribeColor(0x808B5CF6u) == L"RGBA 139, 92, 246, 50%");
    CHECK(DescribeFiles(3) == L"3 files");
    CHECK(DescribeFiles(3, 1536) == L"3 files  \u00B7  1.5 KB");
    CHECK(DescribeFiles(3, 1536, 1) == L"3 files  \u00B7  1.5 KB  \u00B7  1 missing");
    CHECK(DescribeFiles(1, 0, 1) == L"1 file  \u00B7  missing");
    CHECK(OpenableUrl(L" www.example.com ") == L"https://www.example.com");
    CHECK(OpenableUrl(L"mailto:team@example.com") == L"mailto:team@example.com");
    CHECK_FALSE(OpenableUrl(L"file:///C:/Windows/System32/calc.exe").has_value());
    CHECK_FALSE(OpenableUrl(L"not a link").has_value());
}

TEST_CASE("settings name shortcuts and sizes the way people read them")
{
    CHECK(DescribeHotkey(kDefaultHotkey) == L"Win + Alt + V");
    CHECK(DescribeHotkey(Hotkey{ hotkey_modifiers::kControl | hotkey_modifiers::kShift, 0x20 }) ==
          L"Ctrl + Shift + Space");
    CHECK(DescribeHotkey(Hotkey{}) == L"None");
    CHECK(OfferedHotkeys().front() == kDefaultHotkey);
    CHECK_FALSE(OfferedHotkeys().back().IsSet());
    CHECK(std::ranges::find(OfferedHistoryLimits(), kDefaultMaxHistoryBytes) != OfferedHistoryLimits().end());
    CHECK(DescribeHistoryLimit(kDefaultMaxHistoryBytes) == L"2 GB");
    CHECK(DescribeHistoryLimit(std::int64_t{ 250 } * 1024 * 1024) == L"250 MB");
}

TEST_CASE("settings say when the lock asks again")
{
    using namespace std::chrono_literals;
    CHECK(OfferedLockGracePeriods().front() == Settings().lockGracePeriod);
    CHECK(std::ranges::is_sorted(OfferedLockGracePeriods()));
    CHECK(DescribeLockGracePeriod(0min) == L"Every time");
    CHECK(DescribeLockGracePeriod(1min) == L"After 1 minute");
    CHECK(DescribeLockGracePeriod(15min) == L"After 15 minutes");
    CHECK(DescribeLockGracePeriod(60min) == L"After 1 hour");
    CHECK(DescribeLockGracePeriod(120min) == L"After 2 hours");
    CHECK(DescribeLockGracePeriod(90min) == L"After 90 minutes");
}

TEST_CASE("the lock explains what Windows Hello answered")
{
    using security::HelloStatus;
    const std::wstring invitation = DescribeLockedState(std::nullopt);
    CHECK(invitation.find(L"Windows Hello") != std::wstring::npos);
    CHECK(DescribeLockedState(HelloStatus::Canceled) == invitation);
    CHECK(DescribeLockedState(HelloStatus::Busy) != invitation);
    CHECK(DescribeLockedState(HelloStatus::TooManyAttempts) != invitation);
    CHECK(DescribeLockedState(HelloStatus::Failed) != invitation);

    // Only the answers that open the popup without asking get a notice.
    CHECK_FALSE(DescribeUnlockedWithoutHello(HelloStatus::NotSetUp).empty());
    CHECK_FALSE(DescribeUnlockedWithoutHello(HelloStatus::DisabledByPolicy).empty());
    CHECK(DescribeUnlockedWithoutHello(HelloStatus::Ok).empty());
    CHECK(DescribeUnlockedWithoutHello(HelloStatus::Canceled).empty());

    CHECK(DescribeLockSetting(HelloStatus::Ok).find(L"PIN") != std::wstring::npos);
    CHECK(DescribeLockSetting(HelloStatus::NotSetUp).find(L"sign-in options") != std::wstring::npos);
    CHECK(DescribeLockSetting(HelloStatus::DisabledByPolicy) != DescribeLockSetting(HelloStatus::Busy));
}

TEST_CASE("preview text style")
{
    CHECK(ChooseTextStyle(L"Short and sweet") == TextStyle::Headline);
    CHECK(ChooseTextStyle(L"line one\nline two") == TextStyle::Body);
    CHECK(ChooseTextStyle(L"if (x) {\n    run();\n}") == TextStyle::Code);
}

TEST_CASE("formatting")
{
    CHECK(FormatRelativeTime(kNow - 10'000, kNow) == L"now");
    CHECK(FormatRelativeTime(kNow - UnixMillis{ 5 } * 60'000, kNow) == L"5m");
    CHECK(FormatCount(1234567) == L"1,234,567");
    CHECK(FormatCount(-42) == L"-42");
    CHECK(FormatByteSize(512) == L"512 B");
    CHECK(FormatByteSize(1536) == L"1.5 KB");
}

TEST_CASE("the popup stays on screen: above the tray, or centered like a launcher")
{
    const RECT work{ 0, 0, 1920, 1040 };  // a 1080p screen with a 40 px taskbar at the bottom

    const RECT tray = PlacePopup({ work, POINT{ 1880, 1060 }, 1.0, PopupAnchor::Tray });
    CHECK(tray.right == 1920 - 12);
    CHECK(tray.bottom == 1040 - 12);
    CHECK(tray.right - tray.left == 840);

    const RECT launcher = PlacePopup({ work, POINT{ 10, 10 }, 1.0, PopupAnchor::Launcher });
    CHECK(launcher.left == (1920 - 840) / 2);
    CHECK(launcher.top >= 0);

    const RECT scaled = PlacePopup({ work, POINT{}, 1.5, PopupAnchor::Launcher });
    CHECK(scaled.right - scaled.left == 1260);

    const RECT cramped = PlacePopup({ RECT{ 0, 0, 600, 400 }, POINT{ 590, 390 }, 1.0, PopupAnchor::Tray });
    CHECK(cramped.left >= 0);
    CHECK(cramped.right <= 600);
}

TEST_CASE("the search box's shortcuts are the ones the README lists")
{
    using enum SearchCommand;
    const auto press = [](std::uint32_t key, bool control = false, bool shift = false) {
        return MapSearchKey({ .key = key, .control = control, .shift = shift, .queryEmpty = false });
    };
    CHECK(press(VK_UP) == SelectPrevious);
    CHECK(press(VK_DOWN) == SelectNext);
    CHECK(press(VK_PRIOR) == PageUp);
    CHECK(press(VK_NEXT) == PageDown);
    CHECK(press(VK_RETURN) == Paste);
    CHECK(press(VK_RETURN, false, true) == PastePlainText);
    CHECK(press(VK_RETURN, true) == CopyOnly);
    CHECK(press(VK_RETURN, true, true) == CopyOnly);
    CHECK(press('O', true) == Open);
    CHECK(press('P', true) == TogglePin);
    CHECK(press(VK_DELETE) == Delete);
    CHECK(press(VK_TAB) == NextFilter);
    CHECK(press(VK_TAB, false, true) == PreviousFilter);
    CHECK(press(VK_OEM_COMMA, true) == ShowSettings);
}

TEST_CASE("Esc clears the query first, then closes the popup")
{
    CHECK(MapSearchKey({ .key = VK_ESCAPE, .queryEmpty = false }) == SearchCommand::ClearQuery);
    CHECK(MapSearchKey({ .key = VK_ESCAPE, .queryEmpty = true }) == SearchCommand::Close);
}

TEST_CASE("other keys are typed into the search box")
{
    CHECK(MapSearchKey({ .key = 'A' }) == SearchCommand::None);
    CHECK(MapSearchKey({ .key = 'O' }) == SearchCommand::None);
    CHECK(MapSearchKey({ .key = 'P', .shift = true }) == SearchCommand::None);
    CHECK(MapSearchKey({ .key = VK_OEM_COMMA }) == SearchCommand::None);
    CHECK(MapSearchKey({ .key = VK_DELETE, .caretAtEnd = false }) == SearchCommand::None);
}
}  // TEST_SUITE("presentation")
