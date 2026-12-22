# Changelog

All notable changes to Clippy. Versions follow [Semantic Versioning](https://semver.org); each one is tagged
`vMAJOR.MINOR.PATCH` and published on every channel from that tag.

## [1.0.0] - 2026-12-22

The first release.

- Keeps everything you copy: text with its formatting, pictures, and the locations of copied files (never their
  content, so copying a large folder costs nothing).
- Opens with Win+Alt+V or a click on the tray icon; search as you type, and Enter pastes into the app you were in.
- Finds text in pictures with Windows' on-device text recognition, so screenshots are searchable by their words.
- Encrypts the history with ChaCha20-Poly1305 under a key protected by your Windows account.
- Skips copies that password managers mark as private, and apps you exclude.
- Optional lock: Windows Hello (your PIN, face or fingerprint) confirms it's you before the history shows, and locking
  the PC locks Clippy too.
- Files: shows them with their icons and sizes, opens them or their folder, and marks files moved since.
- Settings for the shortcut, theme, history size, excluded apps, text recognition and starting with Windows.
- Light and dark themes, following Windows or your choice.
- Free and open source under the MIT License. The ♡ in the popup opens a page to buy me a coffee.
- An installer that needs no administrator rights, and a portable zip.

[1.0.0]: https://github.com/pukapy/clippy/releases/tag/v1.0.0