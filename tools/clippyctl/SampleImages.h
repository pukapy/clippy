#pragma once

#include "ClippyCore/Imaging/Pixels.h"

// Pictures for the sample history (clippyctl seed), drawn with GDI so they need no files: two documents with real
// text on them, which OCR should find, and one picture without any.

namespace clippyctl
{
/// A business-review "screenshot": a window with a title, three figures, a bar chart and a summary line.
[[nodiscard]] clippy::imaging::Pixels DrawReviewScreenshot();

/// A one-page invoice: sender, recipient, line items and a total.
[[nodiscard]] clippy::imaging::Pixels DrawInvoice();

/// Mountains at dusk: a sky gradient, a low sun and two ridges. No text at all.
[[nodiscard]] clippy::imaging::Pixels DrawLandscape();
}  // namespace clippyctl
