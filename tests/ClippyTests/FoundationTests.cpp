#include "TestSupport.h"

#include "ClippyCore/Foundation/InstanceIdentity.h"
#include "ClippyCore/Foundation/Log.h"
#include "ClippyCore/Foundation/Revocable.h"

#include <doctest/doctest.h>

#include <chrono>
#include <future>
#include <string>
#include <thread>

using namespace clippy;
using namespace clippy::test;
using namespace std::chrono_literals;

namespace
{
/// Names int exceptions, the way the app's describer names winrt::hresult_error.
std::wstring DescribeIntException()
{
    try
    {
        throw;
    }
    catch (int code)
    {
        return L"code " + std::to_wstring(code);
    }
    catch (...)
    {
        return {};
    }
}
}  // namespace

TEST_SUITE("foundation")
{
TEST_CASE("a revoked reference is never used again")
{
    int value = 41;
    Revocable<int> shared(value);

    CHECK(shared.Use([](int& v) { ++v; }));
    CHECK(value == 42);

    shared.Revoke();
    bool called = false;
    CHECK_FALSE(shared.Use([&](int&) { called = true; }));
    CHECK_FALSE(called);
}

TEST_CASE("revoking waits for a use that is already running")
{
    int value = 0;
    Revocable<int> shared(value);
    std::promise<void> entered;
    std::promise<void> release;

    std::thread worker([&] {
        shared.Use([&](int& v) {
            entered.set_value();
            release.get_future().wait();
            v = 1;
        });
    });
    entered.get_future().wait();

    auto revoking = std::async(std::launch::async, [&] { shared.Revoke(); });
    CHECK(revoking.wait_for(50ms) == std::future_status::timeout);  // blocked while Use() runs

    release.set_value();
    revoking.wait();
    worker.join();
    CHECK(value == 1);  // the running use completed before Revoke() returned
}

TEST_CASE("Guard logs exceptions of every kind and carries on")
{
    const TempDirectory directory;
    const std::filesystem::path logFile = directory.Path() / L"test.log";
    {
        const log::ScopedLogFile scoped(logFile);
        CHECK_FALSE(log::Guard(L"Standard", [] { throw Error("broken"); }));
        CHECK_FALSE(log::Guard(L"Foreign", [] { throw 42; }));

        log::SetForeignExceptionDescriber(&DescribeIntException);
        CHECK_FALSE(log::Guard(L"Described", [] { throw 7; }));
        log::SetForeignExceptionDescriber(nullptr);

        CHECK(log::Guard(L"Fine", [] {}));
    }

    const Bytes bytes = ReadFileBytes(logFile);
    const std::string written(bytes.begin(), bytes.end());
    CHECK(written.find("Standard: broken") != std::string::npos);
    CHECK(written.find("Foreign: unknown error") != std::string::npos);
    CHECK(written.find("Described: code 7") != std::string::npos);
}

TEST_CASE("Try returns the result, or nothing once the action throws")
{
    const TempDirectory directory;
    const std::filesystem::path logFile = directory.Path() / L"test.log";
    {
        const log::ScopedLogFile scoped(logFile);
        CHECK(log::Try(L"Answer", [] { return 42; }) == 42);
        CHECK_FALSE(log::Try(L"Standard", []() -> int { throw Error("broken"); }).has_value());
        CHECK_FALSE(log::Try(L"Foreign", []() -> int { throw 42; }).has_value());
    }

    const Bytes bytes = ReadFileBytes(logFile);
    const std::string written(bytes.begin(), bytes.end());
    CHECK(written.find("Standard: broken") != std::string::npos);
    CHECK(written.find("Foreign: unknown error") != std::string::npos);
    CHECK(written.find("Answer") == std::string::npos);
}

TEST_CASE("a UI test instance is keyed by its data folder and never looks like the installed app")
{
    const InstanceIdentity installed = InstalledInstance();
    CHECK(installed.mutexName == L"Local\\Clippy.SingleInstance");
    CHECK(installed.windowTitle == L"Clippy");
    CHECK_FALSE(installed.test);

    const InstanceIdentity scratch = TestInstance(L"C:\\Scratch\\One");
    CHECK(scratch.test);
    CHECK(scratch.mutexName.starts_with(L"Local\\Clippy.Test."));
    CHECK(scratch.mutexName != installed.mutexName);
    CHECK(scratch.windowTitle != installed.windowTitle);

    const InstanceIdentity respelled = TestInstance(L"c:/scratch/ONE/");
    CHECK(respelled.mutexName == scratch.mutexName);
    CHECK(respelled.windowTitle == scratch.windowTitle);

    const InstanceIdentity other = TestInstance(L"C:\\Scratch\\Two");
    CHECK(other.mutexName != scratch.mutexName);
    CHECK(other.windowTitle != scratch.windowTitle);
}
}  // TEST_SUITE("foundation")
