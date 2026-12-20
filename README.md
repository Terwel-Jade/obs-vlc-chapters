# VLC Chapters for OBS

An OBS Studio plugin that adds a **VLC Chapter Player** source: play any audio or video file through VLC,
jump to chapters and timestamps, and browse them in a Chapters dock.

Status: **milestone 3 (Dock)**. The source is a port of OBS's built-in VLC Video Source under its own id
(`vlc_chapters_source`), so both can be used side by side.

## Chapters dock

Open it from **Docks > Chapters**. It follows the VLC Chapter Player source in the current scene (untick
"Follow current scene" to pick one yourself), shows the file, position and chapter list, and highlights the
chapter that is playing.

- **Double click** a chapter to jump to it. A single click only selects it, so a stray click while live does nothing.
- Right click: jump, copy timestamp, rename or delete (your own timestamps only).
- Search box filters long lists. Previous / Play-Pause / Next, Add Timestamp, and Export (writes
  `<name>.chapters.txt` next to the media file).

## Chapters

Chapters are merged from three places:

1. **Your timestamps**, added with the "Add Timestamp" hotkey (saved in the scene collection, per file).
2. **A sidecar file** next to the media with the same name, which replaces embedded chapters:
   `movie.chapters.txt` (one `0:00 Title` per line), `movie.cue`, `movie.vtt` / `movie.chapters.vtt`
   (WebVTT chapters), or `movie.ffmetadata` (FFmpeg's chapter format).
3. **Chapters embedded in the file** (MP4/M4B chapter tracks, MKV chapters), unless
   "Ignore chapters embedded in the media file" is ticked in the source properties.

Hotkeys (Settings > Hotkeys, per source): Next Chapter, Previous Chapter (within 3 s of a chapter's start it
goes to the one before), Add Timestamp, and Jump to Chapter 1-9.

The time shown in OBS's media controls is smoothed: VLC itself only reports the position every 250-500 ms.

### Source API (procs and signals)

| Kind | Signature |
| --- | --- |
| proc | `get_chapters(out string json)` |
| proc | `get_status(out string path, out int index, out int time_ms, out int duration_ms, out int state)` |
| proc | `jump_to(in int index, out bool ok)`, `seek_ms(in int ms)`, `next_chapter()`, `previous_chapter()` |
| proc | `add_marker(in string title, out bool ok)`, `rename_marker(in int index, in string title, out bool ok)`, `remove_marker(in int index, out bool ok)` |
| proc | `export_chapters(out bool ok, out string path)` writes `<name>.chapters.txt` next to the media |
| signal | `chapters_changed(ptr source)`, `chapter_changed(ptr source, int index)` |

Run the parser tests with `cmake -DENABLE_TESTS=ON` and `ctest`.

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
