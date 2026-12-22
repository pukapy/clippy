<div align="center">

<img src="src/Clippy/Assets/Clippy-256.png" width="88" alt="">

# Clippy

**Everything you copy, encrypted and instantly searchable.**<br>
A small, native clipboard history for Windows.

[**Download**](https://github.com/pukapy/clippy/releases/latest) · [Features](#features) · [Keyboard](#keyboard) ·
[Privacy](PRIVACY.md) · [Support](#support)

<img src=".github/assets/clippy.png" width="720" alt="Clippy's popup: a searchable list of copied links, text, colors, pictures and files, with a preview of the selected one">

</div>

## Features

- **Instant search.** Press **Win+Alt+V** anywhere, or click the tray icon, and type. **Enter** pastes into the app you
  were in.
- **Text, pictures and files.** Formatting is kept. Copied files are remembered by where they are, never copied
  themselves, so a 20 GB folder costs nothing. Files moved since are flagged, and their folder is a click away.
- **Finds text in screenshots.** Windows' own text recognition reads copied pictures on your PC, so a screenshot turns
  up when you search for a word in it.
- **Encrypted.** The history is encrypted with ChaCha20-Poly1305 under a key Windows protects with your account: no
  password to type, and unreadable anywhere else.
- **Private by default.** Passwords from password managers are never recorded, nor anything from the apps you
  exclude. Nothing leaves your PC: no account, no cloud, no telemetry.
- **Locks with Windows Hello.** If you like, Clippy asks for your PIN, face or fingerprint before it shows your
  history, and locks again when you lock your PC.
- **Native and light.** C++ and WinUI 3, in the design of Windows 11, light or dark.

<table>
  <tr>
    <td width="50%"><img src=".github/assets/search-pictures.png" alt="Searching for 'invoice' finds a screenshot of an invoice by the text in it"></td>
    <td width="50%"><img src=".github/assets/files.png" alt="A copy of three files: each with its icon, size, and buttons to open it or show it in its folder"></td>
  </tr>
  <tr>
    <td align="center">Search finds words inside screenshots</td>
    <td align="center">Files stay put; Clippy remembers where</td>
  </tr>
</table>

## Install

**[Download the installer](https://github.com/pukapy/clippy/releases/latest)** (`Clippy-vX.Y.Z-setup-x64.exe`) and
run it. It installs for you alone, needs no administrator rights, and can start Clippy with Windows. Prefer nothing
installed? Take the portable zip, unzip it anywhere and run `Clippy.exe`.

Clippy isn't code-signed yet, so Windows may say it protected your PC the first time: choose **More info**, then
**Run anyway**.

Windows 10 version 2004 or later, x64. Windows 11 recommended.

## Keyboard

| Key | Action |
|---|---|
| type | search |
| ↑ / ↓ | move |
| **Enter** | paste into the app you were in |
| **Shift+Enter** | paste as plain text |
| **Ctrl+Enter** | copy without pasting (pictures and files too) |
| **Ctrl+O** | open a link, or show copied files in their folder |
| **Ctrl+P** | pin, so it's never cleared |
| **Del** | delete |
| **Tab** | next filter: all, text, images, files, pinned |
| **Ctrl+,** | settings |
| **Esc** | clear the search, then close |

The footer shows the keys that apply to the selected clip, and right-clicking a clip offers the same actions.

## Settings

The gear in the footer, **Ctrl+,** or the tray icon's menu open them. Everything applies at once:

- pause recording, find text in pictures, apps never recorded (password managers are on the list from the start);
- lock with Windows Hello, and how soon it asks again;
- the shortcut, start with Windows, light or dark;
- the history's size limit (past it, the oldest unpinned clips go first), where it's kept, clear history.

<img src=".github/assets/settings.png" width="560" alt="Clippy's settings: recording, shortcut and look, storage">

## Privacy

Your history stays on your PC, in `%LOCALAPPDATA%\Clippy`, encrypted. Clippy has no network features at all. Copies
that apps mark as private aren't recorded. The [privacy policy](PRIVACY.md) has the details.

## Build from source

You need Visual Studio 2026 with *Desktop development with C++* (and *C++ Clang tools* to format the code).

```powershell
pwsh ./build.ps1 -Test          # restore packages, build Release, run the unit tests
pwsh ./scripts/package.ps1      # the installer and portable zip, in dist\ (the installer needs Inno Setup 6.5+)
```

| Path | What |
|---|---|
| `src/ClippyCore` | Everything except the UI: capture, encryption, storage and search, images, paste. Unit-tested. |
| `src/Clippy` | The WinUI 3 app: tray, shortcut, popup and settings. |
| `tests/ClippyTests` | Unit tests. |
| `tools/clippyctl` | Command-line tool to inspect the encrypted history. |
| `installer`, `scripts` | The installer, packaging and icons. |

What changed in each version: [CHANGELOG.md](CHANGELOG.md).

## Feedback

Bugs and ideas are welcome: [open an issue](https://github.com/pukapy/clippy/issues).

## Support

Clippy is free. If it saves you time, you can [buy me a coffee](https://buymeacoffee.com/pukapy).

## License

Clippy is free and open source, under the [MIT License](LICENSE).
