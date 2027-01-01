# Changelog

Notable changes in each Perigee release. Full notes and downloads are on the
[releases page](https://github.com/BarMy49/perigee/releases), and the release
text lives in [packaging/release-notes](packaging/release-notes).

## 7.1.0 (2027-01-01)

- **Settings → Session profile** lets you create, edit, rename and delete
  profiles. Programming and Gaming are now just the starting entries, and saved
  profiles are kept. The floating profile button lists every profile and has a
  **Manage profiles** entry.
- The in-stream menu (**Ctrl+Alt+Shift+O**) is a dark card with numbered rows
  instead of outlined text. It scales with the stream window and the display. Its
  actions and keys are the same.
- **Settings → Keyboard shortcuts** is easier to read and change. Shortcuts are
  grouped, explained and shown as full key combinations. Select one and press a
  letter to change it. Changes save right away, and a letter that is already
  taken can be swapped.
- Mouse, keyboard, touchscreen and gamepad settings show their explanations
  under each option instead of in tooltips, next to the keyboard shortcuts.
- Shortcut hints in Settings follow your own letters instead of the defaults.
- Catches up with upstream Moonlight Qt master up to `f84445e5`, about 250
  changes made since 7.0.2:
  - PCs are now recognized by their certificate, so the same PC is found again
    more reliably. Saved PCs keep their pairing and Perigee options. PCs added
    from now on show as offline if you go back to 7.0.2 or older.
  - New installs create stronger RSA-4096 pairing keys, which GeForce Experience
    can't pair with. Existing keys are kept, and so is pairing with them. For a
    new GeForce Experience pairing, start Perigee with
    `CLIENT_KEY_ALGORITHM=RSA CLIENT_KEY_PARAMETER=2048` before the first run.
  - Discord Rich Presence now also works on Linux and is on by default. It can be
    turned off in Settings.
  - Hosts whose certificate comes from a certificate authority no longer have it
    pinned, so clipboard and Apollo options are off for them. Sunshine and Apollo
    normally use self-signed certificates and are not affected.
  - The Windows installer also installs Microsoft's GameInput runtime.
  - Many fixes for the Vulkan, VAAPI, VDPAU, DRM, CUDA and D3D11 renderers, 10-bit
    and HDR colors, gamepads, touch, pairing, box art and ending a stream.
  - Safer handling of data sent by the host, and no more redirects or cookies.
  - Streaming library (moonlight-common-c) and gamepad database updated.
- Importing settings from the latest Moonlight works with its new PC identities.

## 7.0.2 (2026-11-28)

Catches up with upstream [Moonlight Qt](https://github.com/moonlight-stream/moonlight-qt)
master up to `a85f933e`, the 50 upstream changes made since Perigee forked.

- Streaming library (moonlight-common-c) updated with about 55 stability fixes:
  race fixes in video, input and timing, sturdier STUN and RTSP handling, and
  correct setup when starting a second stream.
- Video renderer fixes for VAAPI, Vulkan, CUDA and D3D11, plus better V-Sync
  waiting and dropped-frame counting.
- Audio output restarts on its own if it fails during a stream.
- Gamepad and haptics fixes.
- Pairing key handling fix, and a command-line PIN must have 4 digits.
- Windows builds use Qt 6.12.1, upstream's newer prebuilt libraries and the
  latest MSVC runtime.
- libplacebo bumped to v7.387.0 in the AppImage and Flatpak recipes.

## 7.0.1 (2026-11-27)

- Choosing a session profile loads its settings, and while it is selected,
  setting changes are saved to it. **Current settings** keeps your values
  without a profile.
- Streams started from the command line begin from your current settings,
  including the selected profile. Command-line options still override them.
- Saved profiles keep the settings they last streamed with on first start.

## 7.0.0 (2026-11-27)

Renumbered from 6.2.0-perigee.2 to plain version numbers.

- Sentence-case buttons, menus and settings, larger settings descriptions and
  more room between preference groups.
- Computer cards show Online, Offline or Unpaired and are more compact. An
  empty list shows a hint and an "Add PC manually" button.
- Windows and Fedora ARM64 packages are built in GitHub Actions.
