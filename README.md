# 🎮 Run 1 3DS — 1.0

**Run 1 for Nintendo 3DS!**

This is an unofficial fan-made homebrew port of the classic 2008 Flash game *Run*, originally developed by **Player_03**.

The goal of this project is to bring the original Run experience to Nintendo 3DS while preserving its classic gameplay, graphics, and atmosphere.

### 🆕 What's new in 1.0
**Fixed since Beta 0.9**
- Running, jumping, landing and wall turning now match the original game instead of being a guess
- Tunnels are drawn with the original's tiles, colours and distances
- Jagged edges on tunnels, characters and text are smoothed
- Menus, countdown lights, pause screen and "Level Complete" use the original artwork

**Added**
- Infinite Mode and Edit Mode
- All 8 characters, unlocked as you finish levels
- Intense speed, and Fast now runs at the original's speed
- The original's level select, with a preview of every level
- Countdown sounds
- Full source code and build tools in this repository

Your Beta 0.9 level progress is kept.
### ✨ Features
- 🏃 Movement, jumping and wall turning translated directly from the original game's code, and checked against it
- 🗺️ All 50 original Adventure Mode levels, with level select and previews
- ♾️ Infinite Mode, with the original level generator and difficulty
- 🛠️ Edit Mode: build, play and save your own level
- 👽 All 8 characters, unlocked by finishing levels like in the original
- ⏩ Normal, Fast and Intense speeds (Intense unlocks when you finish a mode)
- 🎵 Original soundtrack and countdown sounds
- 🎮 Buttons or touchscreen, with smoothed edges on both screens
- 💾 Saves your progress, and keeps your progress from Beta 0.9
- 📦 CIA and 3DSX versions for the whole 3DS family

### 🎮 Controls
| | |
|---|---|
| Move | Circle Pad, D-Pad left/right, or touch |
| Jump (hold to jump higher) | A, B, L, R, D-Pad up, or touch |
| Options / pause | START, or tap Options |
| Replay a finished level | Y |
| Change character (menu) | L / R, or tap |
| Level select | Left/right, L / R to skip 5, A to play |
| Editor | Tap tiles; D-Pad up/down scrolls, L / R length, X colour, A play, B menu |
### 📥 Installation

**CIA Version**
1. Download `Run1_2008_3DS.cia`.
2. Install it using a compatible CIA installer.
3. Launch Run 1 from your HOME Menu.

**QR code (modded 3DS with FBI)**

In FBI choose Remote Install, then Scan QR Code, and point the camera at this:

<img src="cia-qr-code.png" alt="QR code for the 1.0 CIA download" width="260">

**3DSX Version**
1. Download `Run1_2008_3DS.3dsx`.
2. Place it in the `/3ds/` folder on your SD card.
3. Launch it through the Homebrew Launcher.

### ⚠️ Differences from the Flash version
- The 3DS top screen is wider, so you see a little more at the sides.
- On-screen hints name the 3DS buttons. Set Controls and Quality options are not needed and were left out.
- No Kongregate login or online level browsing. The editor keeps one level, in `/3ds/Run1_2008_3DS/level.txt`.
- On a real console, sound needs `/3ds/dspfirm.cdc` on the SD card, like other homebrew (dump it with DSP1).

### 🔧 Building
You need Docker and your own copy of `Run.swf`. Source is in `source/`; `Run1_3DS_source.zip` is the old Beta 0.9 source.
- Art and sound: `python tools/build_assets.py Run.swf` (Python with Pillow and NumPy)
- Game: run `tools/docker_build.sh` in the `devkitpro/devkitarm` image with this folder mounted at `/src`
- CIA: `tools/make_cia.ps1` with bannertool and makerom
- Tests: `tests/run_compare.sh` runs this engine against the code inside `Run.swf`; `tests/run_autotest.py` plays the game in Azahar
### ❤️ Credits
**Original Run:** Player_03  
**Nintendo 3DS Port:** Unofficial fan-made homebrew project  
**Built with:** devkitPro and Nintendo 3DS homebrew libraries

**Bug reports and feedback are appreciated!**

*Disclaimer: This is an unofficial fan project, not affiliated with or endorsed by Player_03. Redistribution of original copyrighted assets and music requires permission from the rights holder.*
