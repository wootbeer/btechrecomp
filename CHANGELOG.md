# Changelog

## 0.1.0 (beta)

First release. The whole game plays through on Windows, Linux, Steam Deck and Android. It is a beta, so there may still be bugs.

For this release, **Added** lists things that are new compared to the original game, and **Fixed** lists bugs from the original game that can now be fixed. From the next release on, **Fixed** is for bugs in this project.

### Added

- Runs as a native program on Windows, Linux, Steam Deck and Android. The game code and its sound driver are recompiled; no emulator core runs the game.
- Launcher: checks your ROM, sets up controllers and settings, and has a credits page.
- In-game menu: Esc, Back + Start on a controller, or Back on Android.
- Save states and rewind, with optional controller buttons for them.
- Hold Tab (or Back on a 3-button pad, or Turbo on Android) to fast-forward.
- Screen filters: CRT, scanlines, LCD and bloom. Integer scaling.
- Rebind keys and controller buttons from inside the game.
- Dual-stick play: the left stick walks the legs and the right stick aims the torso.
- Mouse and WASD play: the mouse aims the torso, the buttons fire.
- Cheats: the published Game Genie and Action Replay codes, a mission select, and your own codes in `cheats.txt`.
- Operation REVIVAL (romhacking.net hack #4240) as a mod, from your own copy of its `.ips` file.
- Command-line options for every setting.
- Portable mode: settings, saves and logs stay in the game's folder.
- Add to Steam, with artwork.
- Steam Deck: starts fullscreen and works in Game Mode.
- Android: touch controls that hide when you use a controller, controller support, and a start screen to pick your ROM.

### Fixed

- Optional fix for the red flash when the Rasalhague assembly plant is destroyed too early. The original game corrupts the palette and the screen breaks into speckles and white. Off by default (Esc menu > Fixes).
