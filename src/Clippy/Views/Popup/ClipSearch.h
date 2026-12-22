#pragma once

#include "ClippyCore/Domain/IClipRepository.h"
#include "ClippyCore/Foundation/Revocable.h"

#include <functional>
#include <memory>
#include <vector>

namespace clippy::views
{
/// Runs history searches for the popup without ever blocking the UI thread.
///
/// - Typing schedules a search after a short pause (debounce), so a fast typist triggers one query, not ten.
/// - Queries run on a thread-pool thread; results are delivered back on the UI thread.
/// - Every search gets a generation number. Results of a search that has since been superseded or canceled are
///   dropped, so the list never flickers back to an older query.
///
/// Call from the UI thread; the results handler is invoked on the UI thread.
class ClipSearch
{
public:
    /// @param keepSelection  true for refreshes (a new clip arrived), false for a new query.
    using ResultsHandler = std::function<void(std::vector<ClipRecord> results, bool keepSelection)>;

    /// @param dispatcher  The UI thread's queue: it runs the typing timer and delivers results.
    /// @param onResults   Receives the results of the newest search only.
    ClipSearch(winrt::Microsoft::UI::Dispatching::DispatcherQueue dispatcher, ResultsHandler onResults);
    ~ClipSearch();
    ClipSearch(const ClipSearch&) = delete;
    ClipSearch& operator=(const ClipSearch&) = delete;

    /// Where to search; call once, before the first search (until then searches find nothing). Searches use it
    /// from the thread pool, so the owner revokes it before destroying the repository.
    void Attach(std::shared_ptr<Revocable<IClipRepository>> clips) noexcept;

    /// Searches once the user pauses typing.
    void Schedule(SearchQuery query);

    /// Searches now, in the background.
    void Start(SearchQuery query, bool keepSelection);

    /// Searches now, on the calling thread. For the default view, which is fast and must be ready before the
    /// popup becomes visible (otherwise it would briefly show the previous results).
    [[nodiscard]] std::vector<ClipRecord> RunNow(const SearchQuery& query);

    /// Drops any pending or in-flight search.
    void Cancel() noexcept;

private:
    /// Shared with in-flight searches, which may finish after the ClipSearch that started them is gone.
    struct State;

    /// Runs one query on a thread-pool thread and delivers it on the UI thread if it is still the newest.
    static winrt::fire_and_forget SearchInBackground(std::shared_ptr<State> state, SearchQuery query,
                                                     std::uint64_t generation, bool keepSelection);

    std::shared_ptr<State> m_state;
    winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer m_debounce{ nullptr };
    winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer::Tick_revoker m_debounceRevoker;
    SearchQuery m_pending;
};
}  // namespace clippy::views
