#pragma once

namespace clippyctl
{
/// Creates a new history under %CLIPPY_DATA_DIR% and fills it with a realistic sample history for trying out and
/// reviewing the UI, without touching the clipboard: links, colors, code, prose, pictures with and without text,
/// single files and file lists, and pinned clips, spread over two weeks and with app icons.
///
/// Refuses to run (throws clippy::Error) when CLIPPY_DATA_DIR is not set or already holds a history, so a real
/// history can never be filled with samples. Returns the number of clips added.
int SeedSampleHistory();
}  // namespace clippyctl
