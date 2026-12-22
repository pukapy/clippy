#pragma once

namespace clippy::paste
{
/// How a stored clip goes back to the user. The popup maps these to Enter, Shift+Enter and Ctrl+Enter.
enum class PasteMode
{
    /// Back on the clipboard, then Ctrl+V into the app the user came from.
    Paste,

    /// The same without formatting (file lists become their paths).
    PlainText,

    /// Back on the clipboard only.
    CopyOnly,
};
}  // namespace clippy::paste
