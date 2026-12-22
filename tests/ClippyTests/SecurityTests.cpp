#include "TestSupport.h"

#include "ClippyCore/Capture/ClipFactory.h"
#include "ClippyCore/Foundation/AppPaths.h"
#include "ClippyCore/Foundation/Files.h"
#include "ClippyCore/Foundation/Text.h"
#include "ClippyCore/Security/AppLock.h"
#include "ClippyCore/Security/KeyVault.h"
#include "ClippyCore/Security/SecureRandom.h"
#include "ClippyCore/Security/Sha256.h"
#include "ClippyCore/Storage/HistoryStorage.h"
#include "ClippyCore/Storage/SqliteClipRepository.h"

#include <doctest/doctest.h>

#include <algorithm>

using namespace clippy;
using namespace clippy::test;

TEST_SUITE("security")
{
TEST_CASE("nothing readable reaches the disk, not even the SQLite header")
{
    TestDatabase db;
    const std::wstring marker = L"ZEBRA-MARKER-4242-привет";
    const std::string markerUtf8 = text::ToUtf8(marker);
    const std::string ascii = "ZEBRA-MARKER-4242";

    const auto checkFile = [&](const std::filesystem::path& file) {
        if (!std::filesystem::exists(file))
        {
            return;
        }
        const Bytes bytes = ReadFileBytes(file);
        INFO(text::ToUtf8(file.wstring()));
        CHECK_FALSE(Contains(bytes, markerUtf8.data(), markerUtf8.size()));
        CHECK_FALSE(Contains(bytes, ascii.data(), ascii.size()));
        CHECK_FALSE(Contains(bytes, marker.data(), marker.size() * sizeof(wchar_t)));
        CHECK_FALSE(Contains(bytes, "SQLite format 3", 15));
    };

    storage::SqliteClipRepository clips(*db.database);
    clips.Add(*capture::ClipFactory(Codec()).Create(TextSnapshot(marker + L" and enough words to fill a page")));
    REQUIRE(clips.Search(SearchQuery{ L"MARKER-4242" }).size() == 1);

    checkFile(db.File());
    std::filesystem::path wal = db.File();
    wal += L"-wal";
    checkFile(wal);
    db.database.reset();
    checkFile(db.File());
}

TEST_CASE("a different key cannot open the history")
{
    TestDatabase db;
    const std::filesystem::path file = db.File();
    db.database.reset();
    CHECK_THROWS_AS(static_cast<void>(storage::Database::Open(file, security::RandomBytes(32))),
                    storage::WrongKeyError);
}

TEST_CASE("the key vault creates the key once and never stores it in the clear")
{
    const TempDirectory directory;
    const security::KeyVault vault(directory.Path() / L"key.dpapi");

    CHECK_FALSE(vault.Load().has_value());
    const security::SecretKey created = vault.LoadOrCreate();
    REQUIRE(created.Data().size() == security::KeyVault::kKeySize);

    const auto loaded = vault.Load();
    REQUIRE(loaded.has_value());
    CHECK(std::ranges::equal(created.Data(), loaded->Data()));

    const Bytes onDisk = ReadFileBytes(directory.Path() / L"key.dpapi");
    CHECK_FALSE(Contains(onDisk, created.Data().data(), created.Data().size()));
}

TEST_CASE("a history encrypted with a lost key is set aside and a fresh one starts")
{
    const TempDirectory directory;
    const AppPaths paths(directory.Path());
    {
        const auto storage = storage::HistoryStorage::Open(paths);
        CHECK_FALSE(storage.StartedFresh());
        storage::SqliteClipRepository(*storage.Connect())
            .Add(*capture::ClipFactory(Codec()).Create(TextSnapshot(L"old")));
    }

    // Simulate a reinstall: the key is gone, the encrypted history is still there.
    std::filesystem::remove(paths.KeyFile());

    const auto storage = storage::HistoryStorage::Open(paths);
    CHECK(storage.StartedFresh());
    CHECK(storage::SqliteClipRepository(*storage.Connect()).Count() == 0);
}

TEST_CASE("a key file that can't be decrypted is retired and a fresh history starts")
{
    const TempDirectory directory;
    const AppPaths paths(directory.Path());
    {
        const auto storage = storage::HistoryStorage::Open(paths);
        storage::SqliteClipRepository(*storage.Connect())
            .Add(*capture::ClipFactory(Codec()).Create(TextSnapshot(L"old")));
    }

    // DPAPI refuses this, as it would refuse a key protected by another Windows account.
    files::WriteAtomically(paths.KeyFile(), Bytes{ 1, 2, 3, 4 });

    const auto storage = storage::HistoryStorage::Open(paths);
    CHECK(storage.StartedFresh());
    CHECK(storage::SqliteClipRepository(*storage.Connect()).Count() == 0);
}

TEST_CASE("a key file that can't be read right now never costs the history")
{
    const TempDirectory directory;
    const AppPaths paths(directory.Path());
    {
        const auto storage = storage::HistoryStorage::Open(paths);
        storage::SqliteClipRepository(*storage.Connect())
            .Add(*capture::ClipFactory(Codec()).Create(TextSnapshot(L"kept")));
    }

    {
        // Another process holds the key file: reading fails, renaming would still work. Retiring the key here
        // would set the whole history aside over a passing problem.
        const HANDLE holder = CreateFileW(paths.KeyFile().c_str(), GENERIC_READ, FILE_SHARE_DELETE, nullptr,
                                          OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        REQUIRE(holder != INVALID_HANDLE_VALUE);
        CHECK_THROWS_AS(static_cast<void>(storage::HistoryStorage::Open(paths)), Error);
        CloseHandle(holder);
    }

    const auto storage = storage::HistoryStorage::Open(paths);
    CHECK_FALSE(storage.StartedFresh());
    CHECK(storage::SqliteClipRepository(*storage.Connect()).Count() == 1);
}

TEST_CASE("SHA-256 matches the published test vector")
{
    const Hash256 digest = security::Sha256().Update(std::string_view("abc")).Finish();
    const std::uint8_t expected[] = { 0xba, 0x78, 0x16, 0xbf, 0x8f, 0x01, 0xcf, 0xea, 0x41, 0x41, 0x40,
                                      0xde, 0x5d, 0xae, 0x22, 0x23, 0xb0, 0x03, 0x61, 0xa3, 0x96, 0x17,
                                      0x7a, 0x9c, 0xb4, 0x10, 0xff, 0x61, 0xf2, 0x00, 0x15, 0xad };
    CHECK(std::ranges::equal(digest, expected));
}

TEST_CASE("the lock asks first, then not again until the popup stays closed for the grace period")
{
    using namespace std::chrono_literals;
    security::AppLock lock(true, 5min);
    CHECK(lock.IsEnabled());
    CHECK(lock.LockedOnOpen(1h));
    CHECK(lock.LockedOnOpen(1s));  // nobody has unlocked it yet

    lock.Unlock();
    CHECK_FALSE(lock.LockedOnOpen(4min));
    CHECK_FALSE(lock.LockedOnOpen(1s));
    CHECK(lock.LockedOnOpen(5min));  // the grace period ran out...
    CHECK(lock.LockedOnOpen(1s));    // ...and closing and reopening quickly doesn't bring the unlock back
}

TEST_CASE("the lock can ask at every opening, and locking the PC locks it at once")
{
    using namespace std::chrono_literals;
    security::AppLock everyTime(true, 0min);
    everyTime.Unlock();
    CHECK(everyTime.LockedOnOpen(1ms));

    security::AppLock relaxed(true, 1h);
    relaxed.Unlock();
    relaxed.Lock();
    CHECK(relaxed.LockedOnOpen(1s));
}

TEST_CASE("a lock that is off never asks, and turning it on doesn't lock out whoever turned it on")
{
    using namespace std::chrono_literals;
    security::AppLock lock(false, 0min);
    CHECK_FALSE(lock.IsEnabled());
    CHECK_FALSE(lock.LockedOnOpen(24h));

    lock.Configure(true, 5min);
    CHECK_FALSE(lock.LockedOnOpen(1min));
    CHECK(lock.LockedOnOpen(10min));

    lock.Configure(false, 5min);
    CHECK_FALSE(lock.LockedOnOpen(10min));
}

TEST_CASE("Windows Hello lets the user through when it confirms them, or when it can't ask at all")
{
    using security::HelloStatus;
    CHECK(security::ConfirmsUser(HelloStatus::Ok));
    CHECK(security::ConfirmsUser(HelloStatus::NotSetUp));
    CHECK(security::ConfirmsUser(HelloStatus::DisabledByPolicy));
    CHECK_FALSE(security::ConfirmsUser(HelloStatus::Canceled));
    CHECK_FALSE(security::ConfirmsUser(HelloStatus::Busy));
    CHECK_FALSE(security::ConfirmsUser(HelloStatus::TooManyAttempts));
    CHECK_FALSE(security::ConfirmsUser(HelloStatus::Failed));
}
}  // TEST_SUITE("security")
