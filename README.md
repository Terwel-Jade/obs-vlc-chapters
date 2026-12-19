# VLC Chapters for OBS

An OBS Studio plugin that adds a **VLC Chapter Player** source: play any audio or video file through VLC,
jump to chapters and timestamps, and browse them in a Chapters dock.

Status: **milestone 1 (Player)**. The source is a port of OBS's built-in VLC Video Source under its own id
(`vlc_chapters_source`), so both can be used side by side. Chapters and the dock come in milestones 2 and 3.

## Requirements

- OBS Studio 30 or newer
- VLC 3.0.x, 64-bit, installed in the default location
  - Windows: from videolan.org (the plugin finds it through the registry, like OBS does)
  - macOS: `/Applications/VLC.app` (pick the Apple Silicon or Intel build that matches your Mac, or the universal one)

## Building

This project uses the official [obs-plugintemplate](https://github.com/obsproject/obs-plugintemplate) build system.

- Windows: Visual Studio 2022, CMake 3.28+: `cmake --preset windows-x64` then `cmake --build --preset windows-x64`
- macOS: Xcode 15+, CMake 3.28+: `cmake --preset macos` then `cmake --build --preset macos`
- Linux (development only): install `libobs-dev`, then `cmake -S . -B build -G Ninja && cmake --build build`

The preset builds download OBS sources and prebuilt dependencies automatically. libVLC is loaded at runtime
from your VLC install; only its headers (vendored in `third_party/vlc/include`, LGPL-2.1) are needed to build.

## Installing a build

- Windows: copy the built `obs-vlc-chapters` folder to `C:\ProgramData\obs-studio\plugins\`
- macOS: copy `obs-vlc-chapters.plugin` to `~/Library/Application Support/obs-studio/plugins/`

Then restart OBS and add a source of type **VLC Chapter Player**.

## License

GPL-2.0-or-later. The source starts from OBS Studio's `plugins/vlc-video`.
