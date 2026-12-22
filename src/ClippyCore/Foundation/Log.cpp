#include "ClippyCore/Foundation/Log.h"

#include "ClippyCore/Foundation/Text.h"

#include <windows.h>

#include <atomic>
#include <format>
#include <fstream>
#include <mutex>

namespace clippy::log
{
namespace
{
/// Size at which a log file rotates. Rotation keeps a single previous file (clippy.log.1), so the log never grows
/// beyond about 2 MB in total.
constexpr std::uintmax_t kMaxFileBytes = std::uintmax_t{ 1024 } * 1024;

/// What the log functions share. Created on first use, so code that logs while other files' statics are still
/// being initialized finds it ready.
struct State
{
    /// Guards file and writes to it.
    std::mutex mutex;

    /// The log file; empty for debugger output only.
    std::filesystem::path file;

    std::atomic<ForeignExceptionDescriber> describeForeign = nullptr;
};

State& Shared() noexcept
{
    static State state;
    return state;
}

std::wstring_view LevelName(Level level) noexcept
{
    switch (level)
    {
    case Level::Info:
        return L"info";
    case Level::Warning:
        return L"warning";
    case Level::Error:
        return L"error";
    }
    return L"?";
}

/// Renames a full log to "<file>.1", replacing the previous one.
void RotateIfLarge(const std::filesystem::path& file)
{
    std::error_code error;
    if (std::filesystem::file_size(file, error) > kMaxFileBytes)
    {
        std::filesystem::path previous = file;
        previous += L".1";
        std::filesystem::rename(file, previous, error);
    }
}
}  // namespace

void SetLogFile(std::filesystem::path file)
{
    State& state = Shared();
    const std::lock_guard lock(state.mutex);
    state.file = std::move(file);
}

void Write(Level level, std::wstring_view message) noexcept
{
    try
    {
        SYSTEMTIME now{};
        GetLocalTime(&now);
        const std::wstring line =
            std::format(L"{:04}-{:02}-{:02} {:02}:{:02}:{:02}  {:<7}  {}\n", now.wYear, now.wMonth, now.wDay, now.wHour,
                        now.wMinute, now.wSecond, LevelName(level), message);
        OutputDebugStringW(line.c_str());

        State& state = Shared();
        const std::lock_guard lock(state.mutex);
        if (state.file.empty())
        {
            return;
        }
        RotateIfLarge(state.file);
        std::ofstream stream(state.file, std::ios::app | std::ios::binary);
        stream << text::ToUtf8(line);
    }
    // NOLINTNEXTLINE(bugprone-empty-catch): logging must never take the app down, whatever was thrown
    catch (...)
    {
    }
}

void Exception(std::wstring_view operation, const std::exception& error) noexcept
{
    try
    {
        Write(Level::Error, std::wstring(operation) + L": " + text::ToUtf16(error.what()));
    }
    // NOLINTNEXTLINE(bugprone-empty-catch): logging must never take the app down, whatever was thrown
    catch (...)
    {
    }
}

void SetForeignExceptionDescriber(ForeignExceptionDescriber describer) noexcept
{
    Shared().describeForeign = describer;
}

void ForeignException(std::wstring_view operation) noexcept
{
    try
    {
        std::wstring description;
        if (const ForeignExceptionDescriber describe = Shared().describeForeign)
        {
            description = describe();
        }
        Write(Level::Error, std::format(L"{}: {}", operation, description.empty() ? L"unknown error" : description));
    }
    // The describer rethrows the foreign exception to identify it, so an exception of any type may arrive here.
    // NOLINTNEXTLINE(bugprone-empty-catch): logging must never take the app down, whatever was thrown
    catch (...)
    {
    }
}
}  // namespace clippy::log
