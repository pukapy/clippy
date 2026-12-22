#include "TestSupport.h"

#include "ClippyCore/Capture/ClipFactory.h"
#include "ClippyCore/Storage/Migrations.h"
#include "ClippyCore/Storage/SqliteAppIconCache.h"
#include "ClippyCore/Storage/SqliteClipRepository.h"
#include "ClippyCore/Storage/SqliteSettingsStore.h"

#include <doctest/doctest.h>

using namespace clippy;
using namespace clippy::test;

namespace
{
/// A text clip exactly as the capture pipeline would build it.
NewClip TextClip(const std::wstring& text, const std::wstring& exe = L"notepad.exe")
{
    auto clip = capture::ClipFactory(Codec()).Create(TextSnapshot(text, exe));
    REQUIRE(clip.has_value());
    return *clip;
}

/// A search with room for every clip a test adds.
SearchQuery Query(std::wstring text, ClipFilter filter = ClipFilter::All)
{
    return SearchQuery{ std::move(text), filter, 100 };
}
}  // namespace

TEST_SUITE("storage")
{
TEST_CASE("an identical copy bumps the existing clip instead of adding a duplicate")
{
    const TestDatabase db;
    storage::SqliteClipRepository clips(*db.database);

    const AddResult first = clips.Add(TextClip(L"The quick brown fox"));
    const AddResult again = clips.Add(TextClip(L"The quick brown fox"));

    CHECK(first.inserted);
    CHECK_FALSE(again.inserted);
    CHECK(again.id == first.id);
    CHECK(clips.Find(first.id)->copyCount == 2);
    CHECK(clips.Find(first.id)->textBytes == 19);  // the UTF-8 size of the text alone
    CHECK(clips.Count() == 1);
}

TEST_CASE("search matches substrings, ignores case and accents, and needs every word")
{
    const TestDatabase db;
    storage::SqliteClipRepository clips(*db.database);
    clips.Add(TextClip(L"The quick brown fox jumps over the lazy dog"));
    clips.Add(TextClip(L"https://github.com/utelle/SQLite3MultipleCiphers", L"chrome.exe"));
    clips.Add(TextClip(L"Ünïcödé façade naïve café"));

    CHECK(clips.Search(Query(L"")).size() == 3);
    CHECK(clips.Search(Query(L"uick bro")).size() == 1);
    CHECK(clips.Search(Query(L"QUICK")).size() == 1);
    CHECK(clips.Search(Query(L"ttps://gith")).size() == 1);
    CHECK(clips.Search(Query(L"facade")).size() == 1);
    CHECK(clips.Search(Query(L"fo")).size() == 1);  // short words use LIKE
    CHECK(clips.Search(Query(L"quick zebra")).empty());
    CHECK(clips.Search(Query(L"quick", ClipFilter::Images)).empty());
    CHECK(clips.Search(Query(L"Untitled")).size() == 3);  // window titles are searchable too
    CHECK(clips.Search(Query(L"Un")).size() == 3);        // ... with short words as well
}

TEST_CASE("results are newest first, even within the same millisecond")
{
    const TestDatabase db;
    storage::SqliteClipRepository clips(*db.database);
    clips.Add(TextClip(L"first"));
    clips.Add(TextClip(L"second"));
    clips.Add(TextClip(L"third"));

    const auto results = clips.Search(Query(L""));
    REQUIRE(results.size() == 3);
    CHECK(results[0].preview == L"third");
    CHECK(results[2].preview == L"first");
}

TEST_CASE("pin, mark used, remove and clear")
{
    const TestDatabase db;
    storage::SqliteClipRepository clips(*db.database);
    const ClipId alpha = clips.Add(TextClip(L"alpha clip")).id;
    const ClipId bravo = clips.Add(TextClip(L"bravo clip")).id;

    clips.SetPinned(alpha, true);
    CHECK(clips.Search(Query(L"", ClipFilter::Pinned)).size() == 1);

    clips.MarkUsed(alpha);
    CHECK(clips.Search(Query(L"")).front().id == alpha);

    clips.Remove(bravo);
    CHECK_FALSE(clips.Find(bravo).has_value());
    CHECK(clips.Search(Query(L"bravo")).empty());  // gone from the search index too

    clips.Add(TextClip(L"charlie clip"));
    CHECK(clips.RemoveUnpinned() == 1);
    CHECK(clips.Count() == 1);
    CHECK(clips.Find(alpha)->pinned);
}

TEST_CASE("trimming frees space but never removes pinned clips")
{
    const TestDatabase db;
    storage::SqliteClipRepository clips(*db.database);
    const std::wstring filler(std::size_t{ 50 } * 1024, L'x');
    ClipId pinned = 0;
    for (int i = 0; i < 60; ++i)
    {
        const ClipId id = clips.Add(TextClip(std::to_wstring(i) + L" " + filler)).id;
        if (i == 0)
        {
            pinned = id;
            clips.SetPinned(id, true);
        }
    }

    const std::int64_t before = clips.Count();
    const std::int64_t removed = clips.TrimToSize(std::int64_t{ 2 } * 1024 * 1024);

    CHECK(removed > 0);
    CHECK(clips.Count() == before - removed);
    CHECK(clips.Find(pinned).has_value());
    CHECK(clips.StorageBytes() <= 2 * 1024 * 1024);
}

TEST_CASE("app icons are cached by path, case-insensitively")
{
    const TestDatabase db;
    storage::SqliteAppIconCache icons(*db.database);
    const Bytes png{ 1, 2, 3, 4 };

    CHECK_FALSE(icons.Contains(L"C:\\Apps\\Tool.exe"));
    icons.Save(L"C:\\Apps\\Tool.exe", png);
    CHECK(icons.Contains(L"c:\\apps\\tool.EXE"));
    CHECK(icons.Load(L"C:\\APPS\\TOOL.EXE") == png);
}

TEST_CASE("settings round-trip and default sensibly")
{
    const TestDatabase db;
    storage::SqliteSettingsStore store(*db.database);

    const Settings defaults = store.Load();
    CHECK_FALSE(defaults.recordingPaused);
    CHECK(defaults.maxHistoryBytes == kDefaultMaxHistoryBytes);
    CHECK_FALSE(defaults.excludedApps.empty());

    CHECK(defaults.hotkey == kDefaultHotkey);
    CHECK(defaults.theme == Theme::System);
    CHECK(defaults.recognizeText);
    CHECK_FALSE(defaults.lockEnabled);
    CHECK(defaults.lockGracePeriod == std::chrono::minutes::zero());

    Settings changed = defaults;
    changed.recordingPaused = true;
    changed.welcomeShown = true;
    changed.maxHistoryBytes = 123456;
    changed.excludedApps = { L"vault.exe", L"secret.exe" };
    changed.hotkey = Hotkey{ hotkey_modifiers::kWin | hotkey_modifiers::kShift, 'V' };
    changed.theme = Theme::Dark;
    changed.recognizeText = false;
    changed.lockEnabled = true;
    changed.lockGracePeriod = std::chrono::minutes(15);
    store.Save(changed);

    const Settings loaded = store.Load();
    CHECK(loaded.recordingPaused);
    CHECK(loaded.welcomeShown);
    CHECK(loaded.maxHistoryBytes == 123456);
    CHECK(loaded.excludedApps == changed.excludedApps);
    CHECK(loaded.hotkey == changed.hotkey);
    CHECK(loaded.theme == Theme::Dark);
    CHECK_FALSE(loaded.recognizeText);
    CHECK(loaded.lockEnabled);
    CHECK(loaded.lockGracePeriod == std::chrono::minutes(15));

    changed.hotkey = Hotkey{};  // no shortcut at all
    store.Save(changed);
    CHECK_FALSE(store.Load().hotkey.IsSet());
}

TEST_CASE("a damaged lock grace period falls back to asking every time")
{
    const TestDatabase db;
    storage::SqliteSettingsStore store(*db.database);
    for (const std::string_view stored : { "-5", "100000", "soon" })
    {
        db.database->Prepare("INSERT OR REPLACE INTO settings(key, value) VALUES('lock_grace_minutes', ?);")
            .Bind(1, stored)
            .Run();
        INFO(stored);
        CHECK(store.Load().lockGracePeriod == std::chrono::minutes::zero());
    }
}

TEST_CASE("text found in a picture is stored, searchable and shown in its record")
{
    const TestDatabase db;
    storage::SqliteClipRepository clips(*db.database);
    clipboard::ClipboardSnapshot image;
    image.png = Codec().EncodePng(TestPixels(40, 30));
    const ClipId picture = clips.Add(*capture::ClipFactory(Codec()).Create(image)).id;
    clips.Add(TextClip(L"Plain text never waits for recognition"));

    CHECK(clips.ImagesAwaitingTextRecognition(10) == std::vector<ClipId>{ picture });
    CHECK(clips.LoadRecognizedText(picture).empty());

    clips.SetRecognizedText(picture, L"Quarterly Business Review\nRevenue grew 18%");
    CHECK(clips.ImagesAwaitingTextRecognition(10).empty());
    CHECK(clips.LoadRecognizedText(picture) == L"Quarterly Business Review\nRevenue grew 18%");
    CHECK(clips.Find(picture)->recognizedText.starts_with(L"Quarterly Business Review"));
    CHECK(clips.Search(Query(L"revenue")).size() == 1);  // through the index
    CHECK(clips.Search(Query(L"Q")).size() == 1);        // short words through LIKE

    clips.SetRecognizedText(picture, L"");  // "nothing found" also counts as done
    CHECK(clips.ImagesAwaitingTextRecognition(10).empty());
    CHECK(clips.Search(Query(L"revenue")).empty());
}

TEST_CASE("migrations are idempotent")
{
    TestDatabase db;
    CHECK_NOTHROW(storage::ApplyMigrations(*db.database));
    CHECK_NOTHROW(storage::ApplyMigrations(*storage::Database::Open(db.File(), db.key)));
}
}  // TEST_SUITE("storage")
