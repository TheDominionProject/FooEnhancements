# FooEnhancements

FooEnhancements is a foobar2000 add-on built for listening to audiobooks and long videos with a screen reader. It gives you bookmarks, a jump-to box, and playlists that can't be wiped by accident. It also adds playback speed that keeps the pitch, a sleep timer, subtitles, global hotkeys and an accessible controls window. Everything it does is spoken through NVDA.

## Get it

### Option 1: the whole thing, ready to go (recommended)

This sets up a portable foobar2000 with FooEnhancements, YouTube support, yt-dlp and Deno already installed.

Download [Setup-FoobarPortable.cmd](https://github.com/TheDominionProject/FooEnhancements/releases/latest/download/Setup-FoobarPortable.cmd) and double-click it. Or paste this into Command Prompt:

```
powershell -NoProfile -ExecutionPolicy Bypass -Command "irm https://raw.githubusercontent.com/TheDominionProject/FooEnhancements/main/portable/Setup-FoobarPortable.ps1 -OutFile $env:TEMP\s.ps1; & $env:TEMP\s.ps1"
```

It asks where to put it (by default `C:\foobar2000`), downloads everything, and opens foobar2000 when it's finished.

**Why a setup script instead of a zip?** foobar2000's licence only allows the official, unmodified installer to be shared. A ready-made portable folder with add-ons can't legally be hosted. So the script downloads each piece from its official source and puts them together on your PC. The result is the same.

### Option 2: just the add-on

Already have foobar2000 (version 2, 32 or 64-bit)? Download [foo_enhancements.fb2k-component](https://github.com/TheDominionProject/FooEnhancements/releases/latest/download/foo_enhancements.fb2k-component) and open it. foobar2000 asks to install it, then restarts.

### Moving from your old foobar2000

The first time the portable version starts, it notices an installed foobar2000 and offers to bring over your playlists, bookmarks and settings. If you say yes, it also sets itself up as your player and can uninstall the old copy. Your old playlists are never deleted.

## What it does

- **Bookmarks:** each playlist has its own. `Ctrl+B` sets a quick bookmark and `Ctrl+Shift+J` jumps back to it. `Ctrl+Shift+B` adds named ones, as many as you like.
- **Jump to (`Ctrl+J`):** type a time like `1:23`, `+30` or `-30`, or pick a bookmark.
- **Protected playlist copies (`Ctrl+Shift+S`):** saves a copy of the playlist and carries on playing from it. If anything tries to wipe it, such as opening a file or a YouTube link on top of it, you're asked first.
- **Where am I (`Ctrl+T`):** tells you the time, length, title and track number.
- **Controls window (`Ctrl+Shift+P`):** a window you can tab through, with a seek slider, transport buttons, speed, sleep timer and subtitles.
- **Speed:** 0.5x to 3x without the chipmunk effect. `Ctrl+Shift+Period` is faster, `Comma` is slower and `Slash` is normal.
- **Subtitles:** uses `.srt`, `.vtt` or `.lrc` files that sit next to the track, or synced lyrics stored in the track itself. You can also load a file yourself. Lines are shown in the controls window and spoken.
- **Sleep timer:** stops after some minutes, or at the end of the track.
- **Global hotkeys:** these work from any program.
  - `Ctrl+Shift+Space` plays or pauses.
  - `Ctrl+Alt+Up` and `Down` change the volume.
  - `Ctrl+Alt+Left` and `Right` move 5 seconds; add `Shift` for 30 seconds.
  - `Win+Shift+Y` opens YouTube search from anywhere (`Ctrl+Y` inside foobar2000).
- **Surround and EQ (`Ctrl+Shift+E`, or the Sound button):** headphone surround (virtual 7.1.4), cinema mode for stereo speakers, or real 5.1, 7.1 and 7.1.4 output. Stereo is upmixed: voices go to the centre, bass to the subwoofer, ambience around and above you. Real 5.1 and 7.1 recordings, and the channel bed of Dolby files, play on their own channels or are placed around your head on headphones. Bass, mid, treble and voice clarity sliders. Under Speakers you can move each speaker's angle and height, and set its delay and level.
- **Updates, and YouTube that keeps working:** once a day it checks for new versions of FooEnhancements and foo_youtube. Every time foobar2000 starts, it makes sure yt-dlp and Deno are in place, and once a week it updates them. Check by hand at any time with `Ctrl+Shift+U` or the **Check for updates** button in the controls window. That also tests a YouTube video, search, channel, playlist and live stream, and tells you the result. No cookies or account needed.

Everything is also in foobar2000's **Playback → Enhancements** menu. You'll find the full guide in [Guide.html](Guide.html), which is copied into the portable folder too.

## Build it yourself

You need Windows and Visual Studio 2022 or newer with C++. The free Build Tools work too; `build.cmd` tells you the one command to install them if they're missing.

Double-click `build.cmd`, or run it in Command Prompt. It builds the 32 and 64-bit versions and writes `dist\foo_enhancements.fb2k-component`. The foobar2000 SDK is included in `sdk\`, so there's nothing else to download.

## Credits

- [foobar2000](https://www.foobar2000.org) by Peter Pawlowski. The SDK is included under its own licence.
- [foo_youtube](https://fy.3dyd.com) by 3DYD Soft.
- [yt-dlp](https://github.com/yt-dlp/yt-dlp) and [Deno](https://deno.com).
- The NVDA controller client by NV Access (LGPL).

FooEnhancements itself is under the MIT licence.
