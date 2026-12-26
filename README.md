# RutaWave (Qt)

**English** · [Українська](README.uk.md)

[![Build](https://github.com/NoJustify/ruta-wave-qt/actions/workflows/build.yml/badge.svg)](https://github.com/NoJustify/ruta-wave-qt/actions/workflows/build.yml)
[![Release](https://img.shields.io/github/v/release/NoJustify/ruta-wave-qt)](https://github.com/NoJustify/ruta-wave-qt/releases)

A YouTube Music client for Linux and Windows with a native Qt 6 interface. It is a port of
[RutaWave for macOS](https://github.com/AratKruglik/ruta-wave) by Oleksii Kruhlyk (MIT).
Unofficial, and not affiliated with Google or YouTube.

![The RutaWave home page](docs/screenshot.webp)

## Why not just the web app?

The music still comes from the site's own player, but its page exists only while it is needed. It is not loaded
until you press Play, and it goes away after ten minutes of pause; the track, the position and the queue stay.

| | RutaWave | Web app in Chrome |
| --- | --- | --- |
| Open, nothing playing | ≈ 175 MB | ≈ 290–460 MB |
| Playing | ≈ 400 MB, 5 % of a core | ≈ 490 MB, 10 % of a core |
| After a long pause | ≈ 235 MB | not measured |

Arch Linux, Qt 6.12, a 1280×800 window, the same track, a clean profile without an account; anonymous and shared
memory of all processes as counted by cgroups, within a minute of the start. Both grow with use, so your numbers will be higher.

You also get media keys (MPRIS, Windows media controls), a tray icon, a mini player, lyrics with karaoke,
and an English and Ukrainian interface. Ads for free accounts stay as they are.

## Install

Files are on the [releases page](https://github.com/NoJustify/ruta-wave-qt/releases).

- **Windows 10/11 (64-bit):** the installer or the ZIP. They are not signed, so SmartScreen may warn you.
- **Arch Linux:** `sudo pacman -U rutawave-qt-*.pkg.tar.zst`
- **Other distributions:** build from source.

Home, Explore, charts, search and playback work without signing in. The library, likes and playlists need a
Google account. Google does not allow signing in inside other apps, so RutaWave opens a small window of your own browser (Chrome,
Chromium, Brave, Edge or Vivaldi) with a separate empty profile. Sign in there; the window closes by itself, or close it yourself (on Windows that may be necessary). The app takes the YouTube session from that profile and deletes it. It never sees the password or your usual browser profile. The session
is kept unencrypted in the app's data folder, readable only by you.

## Known limits

- Without an account YouTube sends some tracks (mostly official audio) only up to the 60th second. The plain
  music.youtube.com page in Qt WebEngine behaves the same. Whether signing in lifts this has not been checked.
- Signing in is tested with a real account on Linux; editing a library is not. On Windows only the start and the
  home page are checked, by CI; signing in, sound, media keys and the installer are not.
- Compared with the macOS app there is no pause during calls, automatic updates, multiple selection or undo.

## Build

You need Qt 6.8 or newer with WebEngine and WebChannel, CMake, Ninja and a C++20 compiler.

```bash
cmake -S . -B build -G Ninja && cmake --build build
ctest --test-dir build --output-on-failure
./build/rutawave
```

On Arch, `cd packaging/arch && makepkg -si` builds and installs a package of the committed state. On Windows use
Qt **for MSVC** in the "x64 Native Tools Command Prompt" (there is no WebEngine for MinGW), pass
`-DCMAKE_PREFIX_PATH=C:\Qt\6.8.3\msvc2022_64`, and run `cpack` in `build` for the ZIP and the installer.

## Layout

| Folder | What is there |
| --- | --- |
| `src/parser`, `src/innertube`, `src/apirequest` | InnerTube requests and answers |
| `src/session`, `src/browsersignin` | web profile and session cookies; signing in through the browser |
| `src/player`, `js/` | control of the site's player in a hidden page |
| `src/mediacontrols_*`, `src/tray` | MPRIS, Windows media controls, tray |
| `src/app`, `src/settings` | account, playlists, links; settings |
| `qml/` | interface |
| `tests/` | parser tests on saved and damaged answers; player state, links, settings |

Bugs and ideas are welcome in [issues](https://github.com/NoJustify/ruta-wave-qt/issues). Changes:
[CHANGELOG.md](CHANGELOG.md). License: [MIT](LICENSE).
