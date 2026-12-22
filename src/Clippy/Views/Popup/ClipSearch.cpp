#include "pch.h"
#include "Views/Popup/ClipSearch.h"

#include "ClippyCore/Foundation/Log.h"

#include <atomic>

namespace clippy::views
{
namespace
{
constexpr std::chrono::milliseconds kTypingPause{ 90 };

/// Runs one query on the calling thread. nullopt when access to the history has been revoked (Clippy is
/// shutting down); an empty list when nothing is attached yet or the search failed (the error is logged).
std::optional<std::vector<ClipRecord>> RunSearch(Revocable<IClipRepository>* clips, const SearchQuery& query)
{
    std::vector<ClipRecord> results;
    if (clips == nullptr)
    {
        return results;
    }
    bool revoked = false;
    log::Guard(L"Search the history", [&] {
        revoked = !clips->Use([&](IClipRepository& repository) { results = repository.Search(query); });
    });
    if (revoked)
    {
        return std::nullopt;
    }
    return results;
}
}  // namespace

struct ClipSearch::State
{
    winrt::Microsoft::UI::Dispatching::DispatcherQueue dispatcher{ nullptr };
    ResultsHandler onResults;

    /// Set once by Attach(), before any search starts.
    std::shared_ptr<Revocable<IClipRepository>> clips;

    /// The newest search's generation; results of older ones are discarded.
    std::atomic<std::uint64_t> generation = 0;
};

ClipSearch::ClipSearch(winrt::Microsoft::UI::Dispatching::DispatcherQueue dispatcher, ResultsHandler onResults)
    : m_state(std::make_shared<State>())
{
    m_state->dispatcher = dispatcher;
    m_state->onResults = std::move(onResults);

    m_debounce = dispatcher.CreateTimer();
    m_debounce.Interval(kTypingPause);
    m_debounce.IsRepeating(false);
    m_debounceRevoker = m_debounce.Tick(winrt::auto_revoke, [this](auto&&, auto&&) { Start(m_pending, false); });
}

ClipSearch::~ClipSearch()
{
    Cancel();
}

void ClipSearch::Attach(std::shared_ptr<Revocable<IClipRepository>> clips) noexcept
{
    m_state->clips = std::move(clips);
}

void ClipSearch::Schedule(SearchQuery query)
{
    m_pending = std::move(query);
    m_debounce.Stop();
    m_debounce.Start();
}

void ClipSearch::Start(SearchQuery query, bool keepSelection)
{
    m_debounce.Stop();
    const std::uint64_t generation = ++m_state->generation;
    SearchInBackground(m_state, std::move(query), generation, keepSelection);
}

std::vector<ClipRecord> ClipSearch::RunNow(const SearchQuery& query)
{
    Cancel();
    return RunSearch(m_state->clips.get(), query).value_or(std::vector<ClipRecord>{});
}

void ClipSearch::Cancel() noexcept
{
    ++m_state->generation;  // results of searches already running are dropped from here on
    log::Guard(L"Stop the search timer", [this] { m_debounce.Stop(); });
}

winrt::fire_and_forget ClipSearch::SearchInBackground(std::shared_ptr<State> state, SearchQuery query,
                                                      std::uint64_t generation, bool keepSelection)
{
    // Copied before leaving the UI thread, the only thread that ever assigns state->clips.
    const std::shared_ptr<Revocable<IClipRepository>> clips = state->clips;
    co_await winrt::resume_background();

    std::optional<std::vector<ClipRecord>> results = RunSearch(clips.get(), query);
    if (!results)
    {
        co_return;  // Clippy is shutting down; nobody is waiting for these results
    }

    co_await wil::resume_foreground(state->dispatcher);
    if (generation == state->generation && state->onResults)
    {
        state->onResults(std::move(*results), keepSelection);
    }
}
}  // namespace clippy::views
