# RutaWave (Qt)

**English** · [Українська](README.uk.md)

[![Build](https://github.com/NoJustify/ruta-wave-qt/actions/workflows/build.yml/badge.svg)](https://github.com/NoJustify/ruta-wave-qt/actions/workflows/build.yml)
[![Release](https://img.shields.io/github/v/release/NoJustify/ruta-wave-qt)](https://github.com/NoJustify/ruta-wave-qt/releases)
[![AUR](https://img.shields.io/aur/version/rutawave-qt-bin?label=AUR)](https://aur.archlinux.org/packages/rutawave-qt-bin)

A YouTube Music client for Linux and Windows with a native Qt 6 interface. It is a port of
[RutaWave for macOS](https://github.com/AratKruglik/ruta-wave) by Oleksii Kruhlyk (MIT).
The Qt version is by Bohdan Shtoiko.
Unofficial, and not affiliated with Google or YouTube.

![The RutaWave home page](docs/screenshot.webp)

## Why not just the web app?

The music still comes from the site's own player, but its page exists only while it is needed. It is not loaded
until you press Play, and it goes away after ten minutes of pause; the track, the position and the queue stay.

| | RutaWave | Web app in its own Chrome |
| --- | --- | --- |
| Open, nothing playing | ≈ 145 MB, 0 % CPU | ≈ 470 MB, 2 % CPU |
| Playing | ≈ 350 MB, 6–8 % CPU | ≈ 510 MB, 17 % CPU |
| Playing, after browsing eight pages | ≈ 415 MB, 8 % CPU | ≈ 610 MB, 21–25 % CPU |
| Paused | ≈ 190 MB, 0 % CPU (after ten minutes) | ≈ 495 MB, 2 % CPU |

Arch Linux, Qt 6.12, a 1280×800 window, the same track, a clean profile without an account; anonymous and shared
memory of all processes as counted by cgroups, without the virtual compositor they ran in, within a minute of the
start; CPU is in percent of one core. Both were driven by a script through the same eight pages; RutaWave's ten minutes
of pause were shortened for the measurement, and Chrome was measured half a minute into its pause. Version 0.0.7-2 with the default theme, the average of two runs
of RutaWave and one or two of Chrome (those where its page did not load are left out), on a Ryzen laptop with Radeon 680M graphics; `tests/measure/measure.sh`
repeats it. In real use, with an
account, the app on the same laptop took about 640 MB after a few minutes of playing (counted as PSS, which also
includes shared libraries, so it is not directly comparable with the table). A larger window and a library of
your own take more.

This compares against a browser opened just for music. If a Chromium browser is running anyway, one more tab
with YouTube Music costs less than RutaWave does: about 460 MB on the same machine.

You also get media keys (MPRIS, Windows media controls), a tray icon (on Windows it opens a small player), a mini player, lyrics with karaoke,
an English and Ukrainian interface, and themes: the colour of the cover, the colours of your desktop, eight fixed ones,
or your own colours or picture. Ads for free accounts stay as they are.

## Plasma widget

On KDE Plasma the panel shows the current song. A click opens the controls, like and dislike, and the queue; a middle
click pauses. The magnifier searches for songs right in the widget and opens all other results in the app; the button below it copies the link to the song. The Linux packages include it: right-click the panel, choose "Add Widgets" and find RutaWave.

![The widget in the dark and light Breeze themes](docs/widget.webp)

The widget can follow the theme of the app, with your own picture or a light background too:

![The app and the widget changing themes together](docs/themes.gif)

## Install

Files are on the [releases page](https://github.com/NoJustify/ruta-wave-qt/releases).

- **Windows 10/11 (64-bit):** the installer or the ZIP. They are not signed, so SmartScreen may warn you.
- **Arch Linux:** from the [AUR](https://aur.archlinux.org/packages/rutawave-qt-bin), `paru -S rutawave-qt-bin` (prebuilt) or `paru -S rutawave-qt` (built on your computer);
  or the file: `sudo pacman -U rutawave-qt-*.pkg.tar.zst`
- **Debian 13 and newer:** `sudo apt install ./rutawave-qt_*.deb`
- **Fedora 43:** `sudo dnf install ./rutawave-qt-*.rpm`
- **Other distributions:** build from source. The packages use the system's Qt, which must be 6.8 or newer;
  the deb is built on Debian 13 and the rpm on Fedora 43, and other releases may not accept them.

Home, Explore, charts, search and playback work without signing in. The library, likes and playlists need a
Google account.

## Signing in

Google does not allow signing in inside other apps. RutaWave opens a small window of your own browser (Chrome,
Chromium, Brave, Edge or Vivaldi) with a separate, empty profile. Sign in there; the window closes by itself
(on Windows you may have to close it). The app takes the YouTube session from that profile and deletes the
profile. It never sees your password or your usual browser profile.

The session is kept unencrypted in the app's data folder, in a file only you can read. Signing out in the app
removes it.

## Known limits

- Without an account YouTube sends some tracks (mostly official audio) only up to the 60th second. The plain
  music.youtube.com page in Qt WebEngine behaves the same.
- Signing in is tested with a real account on Linux. Editing playlists, likes and subscriptions with a real
  account is not.
- On Windows, CI checks only that the packaged app starts and opens its window. Signing in, sound, media keys
  and the installer are not tested there.
- Compared with the macOS app there is no pause during calls, automatic updates, multiple selection or undo.

## Build

You need Qt 6.8 or newer (Base, Declarative, Svg, WebChannel, WebEngine; on Windows also WebSockets and
Positioning), CMake, Ninja and a C++20 compiler. On Arch:

```bash
sudo pacman -S --needed cmake ninja qt6-base qt6-declarative qt6-svg qt6-webchannel qt6-webengine
```

```bash
cmake -S . -B build -G Ninja && cmake --build build
```

```bash
ctest --test-dir build --output-on-failure
```

```bash
./build/rutawave
```

Packages: `cd packaging/arch && makepkg -si` on Arch (it builds the committed state), `cd build && cpack -G DEB`
on Debian, `cd build && cpack -G RPM` on Fedora. Without a package, `cmake --install build --prefix ~/.local`
installs for the current user, with the icon and the menu entry.

On Windows use Visual Studio 2022 and Qt **for MSVC** (there is no WebEngine for MinGW). In the "x64 Native
Tools Command Prompt":

```bat
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:\Qt\6.8.3\msvc2022_64
cmake --build build
cd build && cpack
```

`cpack` makes the ZIP and the installer (the installer needs NSIS).

## Layout

| Folder | What is there |
| --- | --- |
| `src/parser`, `src/innertube`, `src/apirequest` | InnerTube requests and answers |
| `src/session`, `src/browsersignin` | web profile and session cookies; signing in through the browser |
| `src/player`, `js/` | control of the site's player in a hidden page |
| `src/mediacontrols_*`, `src/tray` | MPRIS, Windows media controls, tray |
| `plasmoid/` | KDE Plasma widget: controls, ratings, the queue and search (add it with "Add Widgets") |
| `src/app`, `src/settings` | account, playlists, links; settings |
| `qml/` | interface |
| `tests/` | parser tests on saved and damaged answers; player state, links, settings |

Bugs and ideas are welcome in [issues](https://github.com/NoJustify/ruta-wave-qt/issues). Changes:
[CHANGELOG.md](CHANGELOG.md). License: [MIT](LICENSE).
