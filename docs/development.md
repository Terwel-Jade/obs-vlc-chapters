# Developer notes

## Building

This project uses the official [obs-plugintemplate](https://github.com/obsproject/obs-plugintemplate) build system.

- Windows: Visual Studio 2022, CMake 3.28+: `cmake --preset windows-x64` then `cmake --build --preset windows-x64`
- macOS: Xcode 15+, CMake 3.28+: `cmake --preset macos` then `cmake --build --preset macos`
- Linux (development and tests only): install `libobs-dev` and `qt6-base-dev`, then `cmake -S . -B build -G Ninja && cmake --build build`

The preset builds download OBS sources and prebuilt dependencies automatically. libVLC is loaded at runtime
from your VLC install; only its headers (vendored in `third_party/vlc/include`, LGPL-2.1) are needed to build.

## Tests

Run the chapter file parser tests with `cmake -DENABLE_TESTS=ON` and `ctest`.

## Source API (procs and signals)

| Kind | Signature |
| --- | --- |
| proc | `get_chapters(out string json)` |
| proc | `get_status(out string path, out int index, out int time_ms, out int duration_ms, out int state)` |
| proc | `jump_to(in int index, out bool ok)`, `seek_ms(in int ms)`, `next_chapter()`, `previous_chapter()` |
| proc | `add_marker(in string title, out bool ok)`, `rename_marker(in int index, in string title, out bool ok)`, `remove_marker(in int index, out bool ok)` |
| proc | `export_chapters(out bool ok, out string path)` writes `<name>.chapters.txt` next to the media |
| signal | `chapters_changed(ptr source)`, `chapter_changed(ptr source, int index)` |

The source id is `vlc_chapters_source`, separate from OBS's built-in `vlc_source`, so both can be used side by side.

The time shown in OBS's media controls is smoothed, because VLC itself only reports the position every 250-500 ms.
