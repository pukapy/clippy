# Privacy policy

*Last updated: December 22, 2026*

Clippy keeps a history of what you copy on your PC. This policy explains what that means for your data. In short:
**everything stays on your PC, encrypted, and nothing is ever sent anywhere.**

## What Clippy stores

- **What you copy:** text (with its formatting), pictures, and the locations of copied files. For files, only their
  paths are kept, never their content.
- **Where it came from:** the name of the app and the title of the window you copied from, and its icon.
- **Text in pictures:** the words Windows' built-in text recognition finds in copied pictures, so you can search them.
- **Your settings.**

## Where it is stored

On your PC only, in `%LOCALAPPDATA%\Clippy` (the Microsoft Store version keeps it in its own app data folder). The
history is an encrypted database: every page is encrypted with ChaCha20-Poly1305, under a random key that Windows
protects with your account (DPAPI). Copied off the PC or opened by another Windows account, it can't be read.

## What Clippy does not do

- It does not send anything over the network. It has no accounts, no cloud sync, no analytics and no telemetry.
- It does not record copies that apps mark as private, such as passwords from password managers, nor anything from
  the apps on its "never recorded" list.
- Text recognition runs on your PC, using Windows; pictures never leave it.

## Your control

- Pause recording at any time, or exclude apps, in Clippy's settings.
- Delete single clips, or clear the whole history, from the popup or the settings.
- Lock Clippy with Windows Hello, so that nobody else at your unlocked PC can open your history.
- Uninstalling Clippy asks whether to delete the history too. You can also delete the folder above yourself.

## Contact

Questions about privacy: open an issue at [github.com/pukapy/clippy](https://github.com/pukapy/clippy/issues).
