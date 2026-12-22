#include "SampleHistory.h"

#include "SampleImages.h"

#include "ClippyCore/Capture/ClipFactory.h"
#include "ClippyCore/Clipboard/FileDrop.h"
#include "ClippyCore/Foundation/AppPaths.h"
#include "ClippyCore/Foundation/Error.h"
#include "ClippyCore/Foundation/Files.h"
#include "ClippyCore/Foundation/Text.h"
#include "ClippyCore/Foundation/Time.h"
#include "ClippyCore/Imaging/ImageCodec.h"
#include "ClippyCore/Platform/AppIcon.h"
#include "ClippyCore/Platform/ComApartment.h"
#include "ClippyCore/Storage/Database.h"
#include "ClippyCore/Storage/HistoryStorage.h"
#include "ClippyCore/Storage/SqliteAppIconCache.h"
#include "ClippyCore/Storage/SqliteClipRepository.h"
#include "ClippyCore/Storage/SqliteSettingsStore.h"

#include <filesystem>
#include <format>
#include <string_view>
#include <vector>

namespace clippyctl
{
namespace
{
using namespace clippy;

/// Pixels, as the capture pipeline extracts them.
constexpr int kAppIconSize = 64;

/// An app that sample clips come from. Its path is used only when it exists on this PC; rows from apps that
/// aren't installed show a glyph instead of an icon, as they would for real.
struct SampleApp
{
    std::wstring_view exeName;

    /// May contain %VARIABLES%.
    std::wstring_view path;

    std::wstring_view name;
};

constexpr SampleApp kEdge{ L"msedge.exe", L"%ProgramFiles(x86)%\\Microsoft\\Edge\\Application\\msedge.exe",
                           L"Microsoft Edge" };
constexpr SampleApp kExplorer{ L"explorer.exe", L"%WINDIR%\\explorer.exe", L"File Explorer" };
constexpr SampleApp kNotepad{ L"notepad.exe", L"%WINDIR%\\System32\\notepad.exe", L"Notepad" };
constexpr SampleApp kPowerShell{ L"powershell.exe", L"%WINDIR%\\System32\\WindowsPowerShell\\v1.0\\powershell.exe",
                                 L"Windows PowerShell" };
constexpr SampleApp kCode{ L"Code.exe", L"%LOCALAPPDATA%\\Programs\\Microsoft VS Code\\Code.exe",
                           L"Visual Studio Code" };
constexpr SampleApp kSnippingTool{ L"SnippingTool.exe", L"%WINDIR%\\System32\\SnippingTool.exe", L"Snipping Tool" };

/// One sample clip. Exactly one of text, files and picture is set.
struct Sample
{
    int minutesAgo = 0;
    const SampleApp* app = nullptr;
    std::wstring_view windowTitle;
    std::wstring_view text;

    /// Offered next to text, as a browser would.
    std::string_view htmlFragment;

    std::vector<std::wstring> files;
    imaging::Pixels (*picture)() = nullptr;
    int copies = 1;
    bool pinned = false;
};

constexpr int kHour = 60;
constexpr int kDay = 24 * kHour;

/// sampleFiles: a folder of real files for the file clips to point at (see CreateSampleFiles()).
std::vector<Sample> Samples(const std::filesystem::path& sampleFiles)
{
    const auto in = [&](const wchar_t* name) { return (sampleFiles / name).wstring(); };
    return {
        { .minutesAgo = 2,
          .app = &kEdge,
          .windowTitle = L"Releases \u00B7 microsoft/WindowsAppSDK - Microsoft Edge",
          .text = L"https://github.com/microsoft/WindowsAppSDK/releases" },
        { .minutesAgo = 7, .app = &kSnippingTool, .windowTitle = L"Snipping Tool", .picture = DrawReviewScreenshot },
        { .minutesAgo = 16,
          .app = &kCode,
          .windowTitle = L"ClipSearch.cpp - clippy - Visual Studio Code",
          .text = L"for (const ClipRecord& clip : clips.Search(query))\n"
                  L"{\n"
                  L"    if (clip.pinned)\n"
                  L"    {\n"
                  L"        keep.push_back(clip.id);\n"
                  L"    }\n"
                  L"}" },
        { .minutesAgo = 31,
          .app = &kEdge,
          .windowTitle = L"Brand colors - Microsoft Edge",
          .text = L"#8B5CF6",
          .htmlFragment = "<code>#8B5CF6</code>" },
        { .minutesAgo = 48,
          .app = &kExplorer,
          .windowTitle = L"Documents - File Explorer",
          .files = { in(L"Quarterly report.pdf"), in(L"Budget 2027.xlsx"), in(L"Launch checklist.docx") } },
        { .minutesAgo = 75,
          .app = &kEdge,
          .windowTitle = L"Inbox - Outlook - Microsoft Edge",
          .text = L"Hi team,\n\nThe launch review moved to Thursday at 10:00. Please bring the final numbers and "
                  L"the updated roadmap; we'll go through the open risks first.\n\nThanks,\nMaya",
          .htmlFragment = "<p>Hi team,</p><p>The launch review moved to <b>Thursday at 10:00</b>.</p>" },
        { .minutesAgo = 2 * kHour + 10,
          .app = &kNotepad,
          .windowTitle = L"notes.txt - Notepad",
          .text = L"ship it \U0001F680",
          .copies = 3 },
        { .minutesAgo = 3 * kHour + 5,
          .app = &kPowerShell,
          .windowTitle = L"Windows PowerShell",
          .text = L"winget install --id Microsoft.PowerToys --source winget" },
        { .minutesAgo = 5 * kHour + 20,
          .app = &kEdge,
          .windowTitle = L"Mountains at dusk - Microsoft Edge",
          .picture = DrawLandscape },
        { .minutesAgo = kDay - 30,
          .app = &kEdge,
          .windowTitle = L"Contact us - Microsoft Edge",
          .text = L"One Microsoft Way\nRedmond, WA 98052" },
        { .minutesAgo = kDay + 2 * kHour,
          .app = &kCode,
          .windowTitle = L"package.json - clippy - Visual Studio Code",
          .text = L"{\n  \"name\": \"clippy\",\n  \"version\": \"1.0.0\",\n  \"private\": true,\n"
                  L"  \"scripts\": { \"build\": \"pwsh ./build.ps1\" }\n}" },
        { .minutesAgo = 2 * kDay + 3 * kHour,
          .app = &kEdge,
          .windowTitle = L"Choose boring technology - Microsoft Edge",
          .text = L"Every new tool a team adopts comes with a cost that is easy to underestimate: someone has "
                  L"to learn it, someone has to keep it running, and someone has to understand its failure "
                  L"modes at three in the morning. The tools a team already knows well have a different "
                  L"profile. Their problems are documented, their limits are understood, and their surprises "
                  L"have mostly been used up. That doesn't mean never trying anything new; it means spending "
                  L"novelty deliberately, on the few places where it buys something that the familiar tools "
                  L"genuinely cannot provide, and keeping everything else as plain and predictable as possible. "
                  L"Boring is a feature when the goal is to ship the product rather than the infrastructure." },
        { .minutesAgo = 3 * kDay + 2 * kHour,
          .app = &kExplorer,
          .windowTitle = L"Pictures - File Explorer",
          .files = { in(L"Moved away\\Mountains at dusk.png") } },  // never created: shows as missing
        { .minutesAgo = 4 * kDay + 3 * kHour,
          .app = &kNotepad,
          .windowTitle = L"Meeting notes.txt - Notepad",
          .text = L"Meeting notes, Thursday\n\u2022 Decide on the beta date (proposal: January 15)\n"
                  L"\u2022 Review the onboarding flow with design\n\u2022 Owners for the three open bugs" },
        { .minutesAgo = 5 * kDay + kHour,
          .app = &kEdge,
          .windowTitle = L"Contoso support - Microsoft Edge",
          .text = L"+1 (425) 555-0142" },
        { .minutesAgo = 6 * kDay + 4 * kHour,
          .app = &kEdge,
          .windowTitle = L"Tailwind colors - Microsoft Edge",
          .text = L"#3B82F6" },
        { .minutesAgo = 7 * kDay + 2 * kHour,
          .app = &kSnippingTool,
          .windowTitle = L"Snipping Tool",
          .picture = DrawInvoice },
        { .minutesAgo = 9 * kDay,
          .app = &kNotepad,
          .windowTitle = L"Office.txt - Notepad",
          .text = L"Conference room: Building 4, room 210 \u00B7 dial-in 425-555-0199",
          .pinned = true },
        { .minutesAgo = 11 * kDay,
          .app = &kEdge,
          .windowTitle = L"WinUI 3 - Microsoft Edge",
          .text = L"https://learn.microsoft.com/windows/apps/winui/winui3/",
          .copies = 5,
          .pinned = true },
        { .minutesAgo = 13 * kDay,
          .app = &kPowerShell,
          .windowTitle = L"Windows PowerShell",
          .text = L"Get-ChildItem -Recurse -Filter *.log |\n    Where-Object Length -gt 10MB |\n"
                  L"    Remove-Item -WhatIf" },
    };
}

std::wstring Expand(std::wstring_view path)
{
    const std::wstring input(path);
    std::wstring expanded(ExpandEnvironmentStringsW(input.c_str(), nullptr, 0), L'\0');
    const DWORD length = ExpandEnvironmentStringsW(input.c_str(), expanded.data(), static_cast<DWORD>(expanded.size()));
    expanded.resize(length > 0 ? length - 1 : 0);  // the count includes the terminating NUL
    return expanded;
}

ClipSource SourceOf(const SampleApp& app, std::wstring_view windowTitle)
{
    std::wstring path = Expand(app.path);
    std::error_code ignored;
    if (!std::filesystem::exists(path, ignored))
    {
        path.clear();
    }
    return ClipSource{ std::wstring(app.exeName), std::move(path), std::wstring(app.name), std::wstring(windowTitle) };
}

/// A CF_HTML payload ("HTML Format") around fragment, with correct byte offsets in its header.
Bytes HtmlClipboardFormat(std::string_view fragment)
{
    constexpr std::string_view kBefore = "<html><body><!--StartFragment-->";
    constexpr std::string_view kAfter = "<!--EndFragment--></body></html>";
    const auto header = [](std::size_t startHtml, std::size_t endHtml, std::size_t startFragment,
                           std::size_t endFragment) {
        return std::format("Version:0.9\r\nStartHTML:{:010}\r\nEndHTML:{:010}\r\nStartFragment:{:010}\r\n"
                           "EndFragment:{:010}\r\n",
                           startHtml, endHtml, startFragment, endFragment);
    };
    // Every offset is zero-padded to ten digits, so the header's length doesn't depend on the values.
    const std::size_t headerLength = header(0, 0, 0, 0).size();
    const std::size_t startFragment = headerLength + kBefore.size();
    const std::size_t endFragment = startFragment + fragment.size();
    const std::string html = header(headerLength, endFragment + kAfter.size(), startFragment, endFragment) +
                             std::string(kBefore) + std::string(fragment) + std::string(kAfter);
    return Bytes(html.begin(), html.end());
}

/// A few small files in the scratch folder, so file clips point at things that exist: their rows get the
/// real file-type icons and sizes, and "Show in folder" has something to show.
std::filesystem::path CreateSampleFiles(const std::filesystem::path& root)
{
    const std::filesystem::path folder = root / L"Sample files";
    std::filesystem::create_directories(folder);
    const std::pair<const wchar_t*, std::size_t> files[] = {
        { L"Quarterly report.pdf", 243'712 },
        { L"Budget 2027.xlsx", 48'128 },
        { L"Launch checklist.docx", 18'944 },
    };
    for (const auto& [name, size] : files)
    {
        files::WriteAtomically(folder / name, Bytes(size, 0));
    }
    return folder;
}

clipboard::ClipboardSnapshot SnapshotOf(const Sample& sample, imaging::ImageCodec& codec)
{
    clipboard::ClipboardSnapshot snapshot;
    snapshot.source = SourceOf(*sample.app, sample.windowTitle);
    if (sample.picture != nullptr)
    {
        snapshot.png = codec.EncodePng(sample.picture());
    }
    else if (!sample.files.empty())
    {
        snapshot.fileDrop = clipboard::BuildFileDrop(sample.files);
    }
    else
    {
        snapshot.text = std::wstring(sample.text);
        if (!sample.htmlFragment.empty())
        {
            snapshot.html = HtmlClipboardFormat(sample.htmlFragment);
        }
    }
    return snapshot;
}
}  // namespace

// Samples go through the same ClipFactory as real copies, so previews, hashes, thumbnails and payloads are exactly
// what Clippy would have stored. Only the timestamps and copy counts are set afterwards, to spread the clips over time.
int SeedSampleHistory()
{
    if (GetEnvironmentVariableW(L"CLIPPY_DATA_DIR", nullptr, 0) == 0)
    {
        throw Error("seed only fills a scratch history: set CLIPPY_DATA_DIR to an empty folder first");
    }
    const AppPaths paths = AppPaths::Resolve();
    if (std::filesystem::exists(paths.KeyFile()) || std::filesystem::exists(paths.DatabaseFile()))
    {
        throw Error("seed needs an empty folder, but " + text::ToUtf8(paths.Root().wstring()) +
                    " already holds a history");
    }

    const platform::ComApartment com;  // WIC and the shell icon APIs; declared before the codec it outlives
    imaging::ImageCodec codec;
    const capture::ClipFactory factory(codec);
    const storage::HistoryStorage history = storage::HistoryStorage::Open(paths);
    const std::unique_ptr<storage::Database> database = history.Connect();
    storage::SqliteClipRepository clips(*database);
    storage::SqliteAppIconCache icons(*database);

    const UnixMillis now = NowUnixMillis();
    const std::vector<Sample> samples = Samples(CreateSampleFiles(paths.Root()));
    for (const Sample& sample : samples)
    {
        std::optional<NewClip> clip = factory.Create(SnapshotOf(sample, codec));
        if (!clip)
        {
            throw Error("A sample clip could not be built");
        }
        clip->source.appName = std::wstring(sample.app->name);
        const ClipId id = clips.Add(*clip).id;

        const UnixMillis copiedAt = now - std::int64_t{ sample.minutesAgo } * 60'000;
        database->Prepare("UPDATE clips SET created_at = ?, last_used_at = ?, copy_count = ? WHERE id = ?;")
            .Bind(1, copiedAt)
            .Bind(2, copiedAt)
            .Bind(3, std::int64_t{ sample.copies })
            .Bind(4, id)
            .Run();
        if (sample.pinned)
        {
            clips.SetPinned(id, true);
        }

        const std::wstring& exePath = clip->source.exePath;
        if (!exePath.empty() && !icons.Contains(exePath))
        {
            if (const auto icon = platform::ExtractAppIcon(exePath, kAppIconSize))
            {
                icons.Save(exePath, codec.EncodeIconPng(icon.Get()));
            }
        }
    }

    Settings settings;
    settings.welcomeShown = true;  // Clippy starting on this history shouldn't greet with a notification
    storage::SqliteSettingsStore(*database).Save(settings);
    return static_cast<int>(samples.size());
}
}  // namespace clippyctl
