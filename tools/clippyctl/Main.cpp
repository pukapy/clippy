#include "SampleHistory.h"

#include "ClippyCore/Clipboard/ClipboardFormats.h"
#include "ClippyCore/Clipboard/ClipboardWriter.h"
#include "ClippyCore/Clipboard/FileDrop.h"
#include "ClippyCore/Foundation/AppPaths.h"
#include "ClippyCore/Foundation/Files.h"
#include "ClippyCore/Foundation/Text.h"
#include "ClippyCore/Imaging/ImageCodec.h"
#include "ClippyCore/Platform/ComApartment.h"
#include "ClippyCore/Security/KeyVault.h"
#include "ClippyCore/Storage/Database.h"
#include "ClippyCore/Storage/SqliteClipRepository.h"

#include <cstdio>
#include <ctime>
#include <format>
#include <span>

using namespace clippy;

namespace
{
/// A command's arguments, without the command name.
using Arguments = std::span<const std::wstring>;

/// One line of UTF-8 to stdout (wmain switches the console to UTF-8), so any clip text prints intact.
void WriteLine(std::wstring_view line)
{
    const std::string utf8 = text::ToUtf8(line) + "\n";
    std::fwrite(utf8.data(), 1, utf8.size(), stdout);
}

/// The history in %CLIPPY_DATA_DIR% when set, otherwise in %LOCALAPPDATA%\Clippy, opened without side effects: no
/// key is created, and nothing is migrated, trimmed or moved aside.
class HistoryReader
{
public:
    HistoryReader()
    {
        const AppPaths paths = AppPaths::Resolve();
        const auto key = security::KeyVault(paths.KeyFile()).Load();
        if (!key)
        {
            throw Error("There is no Clippy history in " + text::ToUtf8(paths.Root().wstring()) + " yet");
        }
        m_database = storage::Database::Open(paths.DatabaseFile(), key->Data());
        m_clips = std::make_unique<storage::SqliteClipRepository>(*m_database);
    }

    IClipRepository& Clips() { return *m_clips; }

private:
    std::unique_ptr<storage::Database> m_database;

    /// Declared last, so it is destroyed before m_database.
    std::unique_ptr<storage::SqliteClipRepository> m_clips;
};

std::wstring_view KindName(ClipKind kind)
{
    switch (kind)
    {
    case ClipKind::Text:
        return L"text";
    case ClipKind::Image:
        return L"image";
    case ClipKind::Files:
        return L"files";
    }
    return L"?";
}

/// Sortable local time, "2026-12-19 08:35:20".
std::wstring LocalTime(UnixMillis time)
{
    const std::time_t seconds = static_cast<std::time_t>(time / 1000);
    std::tm local{};
    localtime_s(&local, &seconds);
    wchar_t buffer[32] = {};
    std::wcsftime(buffer, std::size(buffer), L"%Y-%m-%d %H:%M:%S", &local);
    return buffer;
}

/// One line per clip (id, kind, last used, copies, pinned, app, preview), then the count.
void PrintClips(const std::vector<ClipRecord>& clips)
{
    for (const ClipRecord& clip : clips)
    {
        const std::wstring& app = clip.source.appName.empty() ? clip.source.exeName : clip.source.appName;
        WriteLine(std::format(L"{:>6}  {:<5}  {}  x{:<3} {}  [{}]  {}", clip.id, KindName(clip.kind),
                              LocalTime(clip.lastUsedAt), clip.copyCount, clip.pinned ? L"pinned" : L"      ", app,
                              clip.preview));
    }
    WriteLine(std::format(L"{} clip(s)", clips.size()));
}

/// The --kind value; throws for an unknown name.
ClipFilter ParseFilter(std::wstring_view name)
{
    if (name == L"text")
    {
        return ClipFilter::Text;
    }
    if (name == L"images")
    {
        return ClipFilter::Images;
    }
    if (name == L"files")
    {
        return ClipFilter::Files;
    }
    if (name == L"pinned")
    {
        return ClipFilter::Pinned;
    }
    throw Error("Unknown kind: " + text::ToUtf8(name));
}

// Commands. Each returns the process exit code; failures are thrown and reported by wmain.

/// Prints the newest clips.
int List(Arguments arguments)
{
    const int count = arguments.empty() ? 20 : std::stoi(arguments[0]);
    PrintClips(HistoryReader().Clips().Search(SearchQuery{ L"", ClipFilter::All, count }));
    return 0;
}

int Search(Arguments arguments)
{
    if (arguments.empty())
    {
        throw Error("search needs some words");
    }
    SearchQuery query{ arguments[0], ClipFilter::All, 100 };
    if (arguments.size() >= 3 && arguments[1] == L"--kind")
    {
        query.filter = ParseFilter(arguments[2]);
    }
    PrintClips(HistoryReader().Clips().Search(query));
    return 0;
}

/// Prints the source and full text of one clip.
int Show(Arguments arguments)
{
    if (arguments.empty())
    {
        throw Error("show needs a clip id");
    }
    HistoryReader history;
    const ClipId id = std::stoll(arguments[0]);
    const auto clip = history.Clips().Find(id);
    if (!clip)
    {
        throw Error("No clip with that id");
    }
    PrintClips({ *clip });
    WriteLine(
        std::format(L"source:  {} | {} | {}", clip->source.exeName, clip->source.exePath, clip->source.windowTitle));
    WriteLine(L"---");
    WriteLine(history.Clips().LoadText(id));
    return 0;
}

/// Prints where the history lives and how big it is.
int Stats(Arguments)
{
    HistoryReader history;
    WriteLine(std::format(L"data:   {}", AppPaths::Resolve().Root().wstring()));
    WriteLine(std::format(L"clips:  {}", history.Clips().Count()));
    WriteLine(std::format(L"bytes:  {}", history.Clips().StorageBytes()));
    return 0;
}

/// A message-only window: Windows requires a window to own what is put on the clipboard.
class ClipboardOwnerWindow
{
public:
    ClipboardOwnerWindow()
        : m_window(CreateWindowExW(0, L"STATIC", L"clippyctl", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, nullptr, nullptr))
    {
    }

    ~ClipboardOwnerWindow() { DestroyWindow(m_window); }

    ClipboardOwnerWindow(const ClipboardOwnerWindow&) = delete;
    ClipboardOwnerWindow& operator=(const ClipboardOwnerWindow&) = delete;

    [[nodiscard]] HWND Handle() const noexcept { return m_window; }

private:
    HWND m_window = nullptr;
};

/// Replaces the clipboard content, as an app copying something would.
int PutOnClipboard(const std::vector<clipboard::ClipboardData>& data)
{
    const ClipboardOwnerWindow owner;
    const auto sequence = clipboard::ClipboardWriter(owner.Handle()).Write(data);
    if (!sequence)
    {
        throw Error("The clipboard is busy");
    }
    WriteLine(std::format(L"clipboard updated (sequence {})", *sequence));
    return 0;
}

/// Puts text on the clipboard; --private marks it the way password managers do.
int PutText(Arguments arguments)
{
    if (arguments.empty())
    {
        throw Error("put-text needs the text");
    }
    std::vector<clipboard::ClipboardData> data{ clipboard::UnicodeText(arguments[0]) };
    if (arguments.size() >= 2 && arguments[1] == L"--private")
    {
        // The marker's presence is what counts; its content is irrelevant.
        data.push_back(clipboard::DwordValue(clipboard::formats::ExcludeFromMonitoring(), 0));
    }
    return PutOnClipboard(data);
}

int PutImage(Arguments arguments)
{
    if (arguments.empty())
    {
        throw Error("put-image needs an image file");
    }
    const platform::ComApartment com;  // before the codec, which must be destroyed while COM is still up
    imaging::ImageCodec codec;
    const imaging::Pixels pixels = codec.Decode(files::ReadAll(arguments[0]));
    return PutOnClipboard(
        { { CF_DIB, codec.EncodeDib(pixels) }, { clipboard::formats::Png(), codec.EncodePng(pixels) } });
}

int PutFiles(Arguments arguments)
{
    if (arguments.empty())
    {
        throw Error("put-files needs at least one path");
    }
    std::vector<std::wstring> paths;
    for (const std::wstring& path : arguments)
    {
        paths.push_back(std::filesystem::absolute(path).wstring());
    }
    // Drop effect 1 is DROPEFFECT_COPY, what Explorer's Copy command offers.
    return PutOnClipboard({ { CF_HDROP, clipboard::BuildFileDrop(paths) },
                            clipboard::DwordValue(clipboard::formats::PreferredDropEffect(), 1) });
}

/// Fills an empty scratch CLIPPY_DATA_DIR with sample clips.
int Seed(Arguments)
{
    const int count = clippyctl::SeedSampleHistory();
    WriteLine(std::format(L"seeded {} sample clips into {}", count, AppPaths::Resolve().Root().wstring()));
    return 0;
}

/// One entry of the command table: what to type, how to use it, and what runs.
struct Command
{
    std::wstring_view name;
    std::wstring_view usage;
    int (*run)(Arguments arguments);
};

constexpr Command kCommands[] = {
    { L"list", L"list [count]", List },
    { L"search", L"search <words> [--kind text|images|files|pinned]", Search },
    { L"show", L"show <id>", Show },
    { L"stats", L"stats", Stats },
    { L"put-text", L"put-text <text> [--private]", PutText },
    { L"put-image", L"put-image <file>", PutImage },
    { L"put-files", L"put-files <path>...", PutFiles },
    { L"seed", L"seed                (only into an empty scratch CLIPPY_DATA_DIR)", Seed },
};

/// Lists the commands; returns exit code 2, the convention for a usage error.
int PrintUsage()
{
    WriteLine(L"usage: clippyctl <command>");
    for (const Command& command : kCommands)
    {
        WriteLine(std::format(L"  {}", command.usage));
    }
    return 2;
}
}  // namespace

/// clippyctl is a console companion for development and testing. It reads Clippy's encrypted history, puts test
/// content on the clipboard for a running Clippy to capture, and fills scratch histories with samples. Apart from
/// seed, which only ever creates a new scratch history, it never creates a key and never migrates, trims or moves a
/// history aside.
int wmain(int argc, wchar_t** argv)
{
    SetConsoleOutputCP(CP_UTF8);
    const std::vector<std::wstring> arguments(argv + 1, argv + argc);
    if (arguments.empty())
    {
        return PrintUsage();
    }

    for (const Command& command : kCommands)
    {
        if (arguments[0] == command.name)
        {
            try
            {
                return command.run(Arguments(arguments).subspan(1));
            }
            catch (const std::exception& error)
            {
                std::fprintf(stderr, "error: %s\n", error.what());
                return 1;
            }
        }
    }
    return PrintUsage();
}
