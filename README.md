<p align="center">
  <img src="docs/images/icon.png" width="96" alt="VLC Chapters icon">
</p>

<h1 align="center">VLC Chapters for OBS</h1>

<p align="center">
  Play a video or audio file in OBS Studio and jump straight to any chapter.
</p>

<p align="center">
  <a href="https://github.com/Terwel-Jade/obs-vlc-chapters/releases/latest"><b>Download for Windows and macOS</b></a>
</p>

![OBS Studio playing a video, with the Chapters dock on the right listing its chapters](docs/images/obs-overview.png)

## What it does

- **Lists the chapters** of the file you are playing in a dock inside OBS.
- **Jumps to a chapter** with a double click, a button or a hotkey.
- **Saves your own timestamps** while a file plays, without changing the file.
- **Reads chapters** from MP4 and MKV files, or from a simple text file next to your media.

## See it in action

Double click a chapter to jump to it, or use **Previous** and **Next** to step through the list.

![Double clicking chapters in the dock moves the video to that chapter](docs/images/chapter-jump.gif)

## Install

You need:

- **OBS Studio 30** or newer
- **[VLC media player](https://www.videolan.org/vlc/) 3.0**, installed in its default location. On Windows, use the 64-bit version.

### Windows

1. Close OBS.
2. Download the `windows-x64-Installer.exe` file from the [latest release](https://github.com/Terwel-Jade/obs-vlc-chapters/releases/latest) and run it.
3. The installer is not code signed. If Windows shows "Windows protected your PC", click **More info**, then **Run anyway**.

### macOS

1. Close OBS.
2. Download the `macos-universal.pkg` file from the [latest release](https://github.com/Terwel-Jade/obs-vlc-chapters/releases/latest) and double click it.
3. The package is not signed with an Apple Developer ID. If macOS says it cannot verify it, click **Done**, open **System Settings > Privacy & Security**, scroll down and click **Open Anyway**.

Is the source or the dock missing after you restart OBS? See [Troubleshooting](#troubleshooting).

## Get started

1. In the **Sources** panel, click **+** and choose **VLC Chapter Player**.
2. Add your video or audio file to the **Playlist** and click **OK**.
3. Open **Docks > Chapters**.
4. Double click a chapter to jump to it.

## The Chapters dock

<img src="docs/images/chapters-dock.png" width="400" alt="The Chapters dock with the source, position, search box, chapter list and buttons">

The chapter that is playing is shown in **bold**. The **From** column tells you where each chapter came from:

| From | Meaning |
| --- | --- |
| File | Saved inside the media file |
| Chapter file | Read from a text file next to the media |
| Mine | A timestamp you added |

A single click only selects a chapter, so a stray click while you are live does nothing.

The dock follows the player in your current scene. Untick **Follow current scene** to choose a player yourself.

### Add your own timestamps

Click **Add Timestamp** while the file plays and give it a name. Timestamps are saved with your OBS scene collection.

<img src="docs/images/add-timestamp.png" width="228" alt="The Add Timestamp window with a title typed in">

### Search and edit

Type in the search box to shorten a long list. Right click a chapter to jump to it or copy its time. You can also rename or delete timestamps you added.

<img src="docs/images/dock-search.png" width="380" alt="The dock showing only chapters that match the search"> <img src="docs/images/dock-right-click.png" width="380" alt="The right click menu with Jump to Chapter, Copy Timestamp, Rename and Delete">

## Hotkeys

Set these in **Settings > Hotkeys**, under the name of your VLC Chapter Player source:

| Hotkey | What it does |
| --- | --- |
| Next Chapter | Goes to the next chapter |
| Previous Chapter | Restarts the current chapter, or goes to the one before if you are in its first 3 seconds |
| Add Timestamp | Saves the current position |
| Jump to Chapter 1 to 9 | Goes straight to that chapter |

## Use a chapter file

If your media has no chapters, put a text file with the same name next to it. For `workshop.mp4`, create `workshop.chapters.txt`:

```text
0:00 Welcome
1:35 Choosing your beans
4:50 Grind size explained
```

**Export** in the dock creates this file from the current list.

The plugin also reads `.cue`, `.vtt` (WebVTT) and `.ffmetadata` (FFmpeg) files. A chapter file replaces the chapters inside the media. Your own timestamps are always kept.

## Troubleshooting

**The VLC Chapter Player source and the dock are missing.** The plugin could not find VLC. Check that VLC 3.0 is installed in its default location, then restart OBS. On Windows it must be the 64-bit version. On a Mac it must be in Applications and match your Mac (Apple Silicon, Intel or universal).

**They are still missing on macOS.** macOS may have blocked the plugin. Run this in Terminal, then restart OBS:

```sh
xattr -r -d com.apple.quarantine ~/Library/Application\ Support/obs-studio/plugins/obs-vlc-chapters.plugin
```

**No chapters are listed.** The file may not contain any. Add your own timestamps or use a [chapter file](#use-a-chapter-file). Also check that **Ignore chapters embedded in the media file** is unticked in the source properties.

**Something else?** [Open an issue](https://github.com/Terwel-Jade/obs-vlc-chapters/issues) with your OBS version, your operating system and the OBS log file.

## Uninstall

- **Windows:** open **Settings > Apps** and uninstall **VLC Chapters for OBS**.
- **macOS:** delete `obs-vlc-chapters.plugin` from `~/Library/Application Support/obs-studio/plugins/`.

## For developers

Build steps and the source API are in the [developer notes](docs/development.md).

## License

[GPL-2.0-or-later](LICENSE). The player is based on the VLC Video Source in [OBS Studio](https://github.com/obsproject/obs-studio). This is an independent project, not made or endorsed by the OBS Project or VideoLAN.
