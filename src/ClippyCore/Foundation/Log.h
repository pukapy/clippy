#pragma once

#include <exception>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

// The process-wide diagnostic log: always the debugger output, plus a small rotating file while one is set. A tray
// app has nowhere else to report problems, so failures caught at boundaries end up here. Clip content is never
// logged, only what happened ("Capture a clip: ...").

namespace clippy::log
{
/// Severity, written into every line.
enum class Level
{
    Info,
    Warning,
    Error,
};

/// Also append messages to this file (kept under about 1 MB by rotation). An empty path stops file logging.
/// Thread-safe.
void SetLogFile(std::filesystem::path file);

/// Sends the log to a file for as long as the object lives. Not nestable: its destructor stops file logging,
/// whatever was set in the meantime.
class ScopedLogFile
{
public:
    explicit ScopedLogFile(std::filesystem::path file) { SetLogFile(std::move(file)); }

    ~ScopedLogFile() { SetLogFile({}); }

    ScopedLogFile(const ScopedLogFile&) = delete;
    ScopedLogFile& operator=(const ScopedLogFile&) = delete;
};

/// One timestamped line (local time) to the debugger output and, while one is set, the log file. Thread-safe and
/// never throws: failing to log must not take the app down.
void Write(Level level, std::wstring_view message) noexcept;

/// Write() at a fixed level.
inline void Info(std::wstring_view message) noexcept
{
    Write(Level::Info, message);
}

inline void Warning(std::wstring_view message) noexcept
{
    Write(Level::Warning, message);
}

inline void Error(std::wstring_view message) noexcept
{
    Write(Level::Error, message);
}

/// Logs "<operation>: <what went wrong>".
void Exception(std::wstring_view operation, const std::exception& error) noexcept;

/// Describes the exception being handled when it is not a std::exception, or returns an empty string for one
/// it doesn't know. Called inside a catch block, so it may rethrow ("throw;") to find out what it is.
using ForeignExceptionDescriber = std::wstring (*)();

/// Lets a layer with exception types of its own (the app: winrt::hresult_error) describe them in the log, without
/// the core depending on that layer. Call once at start-up. Thread-safe.
void SetForeignExceptionDescriber(ForeignExceptionDescriber describer) noexcept;

/// Logs "<operation>: <description>" for the exception being handled that is not a std::exception: what the
/// installed describer says, or "unknown error". Call only from inside a catch block.
void ForeignException(std::wstring_view operation) noexcept;

/// Runs action; an exception is logged instead of propagating. Returns whether the action completed.
/// For boundaries nothing may escape from: event handlers, thread loops, callbacks from Windows.
template <class Action>
bool Guard(std::wstring_view operation, Action&& action) noexcept
{
    try
    {
        std::forward<Action>(action)();
        return true;
    }
    catch (const std::exception& error)
    {
        Exception(operation, error);
    }
    catch (...)
    {
        ForeignException(operation);
    }
    return false;
}

/// Runs action and returns its result. An exception is logged instead of propagating, and the result is then empty.
/// For boundaries that need a value from work that may fail:
///     const std::int64_t count = log::Try(L"Count clips", [&] { return clips.Count(); }).value_or(0);
template <class Action, class Result = std::invoke_result_t<Action>>
[[nodiscard]] std::optional<Result> Try(std::wstring_view operation, Action&& action) noexcept
{
    static_assert(!std::is_void_v<Result>, "an action without a result belongs in Guard");
    try
    {
        return std::forward<Action>(action)();
    }
    catch (const std::exception& error)
    {
        Exception(operation, error);
    }
    catch (...)
    {
        ForeignException(operation);
    }
    return std::nullopt;
}
}  // namespace clippy::log
