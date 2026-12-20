# VLC Chapters for OBS

An OBS Studio plugin that adds a **VLC Chapter Player** source: play any audio or video file through VLC,
jump to chapters and timestamps, and browse them in a Chapters dock.

Version 1.0.0, for Windows and macOS. The source is a port of OBS's built-in VLC Video Source under its own id
(`vlc_chapters_source`), so both can be used side by side.

## Requirements

- OBS Studio 30 or newer
- VLC media player 3.0.x installed in the default location
  - Windows: the 64-bit VLC from videolan.org (the plugin finds it through the registry, like OBS does)
  - macOS: `/Applications/VLC.app` (the Apple Silicon or Intel build that matches your Mac, or the universal one)

## Installing

Download the latest files from the repository's **Releases** page.

### Windows

1. Close OBS.
2. Run `obs-vlc-chapters-<version>-windows-x64-Installer.exe` and follow the steps. It installs into
   `C:\ProgramData\obs-studio\plugins\obs-vlc-chapters`. (The `.zip` has the same files for a manual copy.)
3. Start OBS, add a **VLC Chapter Player** source, and open **Docks > Chapters**.

To uninstall, use Windows Settings > Apps > VLC Chapters for OBS.

### macOS

The macOS package is not signed with an Apple Developer ID, so macOS asks you to allow it once.

1. Close OBS and double click `obs-vlc-chapters-<version>-macos-universal.pkg`.
2. If macOS says it "cannot verify" the package, click **Done**, then open
   **System Settings > Privacy & Security**, scroll down, and click **Open Anyway** next to the message about
   `obs-vlc-chapters`. Confirm with your password and finish the installer.
3. Start OBS. If the source or the Chapters dock does not appear, macOS blocked the plugin itself. Run this once in
   Terminal and restart OBS:

   ```sh
   xattr -r -d com.apple.quarantine ~/Library/Application\ Support/obs-studio/plugins/obs-vlc-chapters.plugin
   ```

If you use the `.zip` instead, copy `obs-vlc-chapters.plugin` to `~/Library/Application Support/obs-studio/plugins/`
and run the same `xattr` command.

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

## Building

This project uses the official [obs-plugintemplate](https://github.com/obsproject/obs-plugintemplate) build system.

- Windows: Visual Studio 2022, CMake 3.28+: `cmake --preset windows-x64` then `cmake --build --preset windows-x64`
- macOS: Xcode 15+, CMake 3.28+: `cmake --preset macos` then `cmake --build --preset macos`
- Linux (development and tests only): install `libobs-dev` and `qt6-base-dev`, then `cmake -S . -B build -G Ninja && cmake --build build`

The preset builds download OBS sources and prebuilt dependencies automatically. libVLC is loaded at runtime
from your VLC install; only its headers (vendored in `third_party/vlc/include`, LGPL-2.1) are needed to build.

## Releasing

Push a version tag (for example `git tag 1.0.1 && git push origin 1.0.1`) after updating `version` in
`buildspec.json`. GitHub Actions builds both platforms and creates a draft release with the Windows installer,
the Windows `.zip`, and the macOS `.pkg` and `.zip`. Review it on the Releases page and publish it.

## License

GPL-2.0-or-later. The source starts from OBS Studio's `plugins/vlc-video`.
