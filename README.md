# 1080 Snowboarding for 3DS

> **Version 0.9.** Plays smoothly on a New 3DS, with working sound.

The N64 game, recompiled to run directly on the New 3DS. It is not an emulator. 

![cover](images/cover.png)

## Support

Donations are very much appreciated, but never required: ☕ [ko-fi.com/mercuryuwu](https://ko-fi.com/mercuryuwu)

## Download

- [Download 0.9 (.zip)](downloads/1080Snowboarding-3DS-v0.9.zip): `.cia` for FBI and `.3dsx` for the Homebrew Launcher.

**No ROM is included.** You need your own copy: 1080 Snowboarding (Japan, USA) (En,Ja), 16 MB.

## Install

Your New 3DS, New 3DS XL or New 2DS XL needs custom firmware (Luma3DS).
1. Unzip the download.
2. Put your ROM (any file name) in `/3ds/1080Snowboarding/` (or `/roms/n64/`) on the SD card.
3. Install `1080Snowboarding3DS.cia` with FBI, or start `Snowboarding3DS.3dsx` from the Homebrew Launcher.

## New in 0.9

- No more thin line across the sky under the race timer.
- Since 0.8: sound that stayed silent for a whole run (after the console slept while the game started) now comes back within half a second.
- Quitting should no longer hang when that happened.
- Since 0.7: new bottom screen.
- Since 0.6: races draw fully, menu pictures are fixed, and a freeze while a race loads is fixed.

## Controls

| 3DS | Game |
|---|---|
| Circle Pad | Analog stick |
| D-Pad | D-Pad |
| A / B | A / B |
| L / R | Z / R |
| START | Start |
| X / Y / ZL / ZR | C buttons |
| SELECT | Settings menu |

Bottom screen: Quick save, Quick load, Slot 1-3, Sound, Frames (Smooth adds in-between pictures), the screen lights, All options, and Quit game (asks first).

## Report a bug

Open a [bug report](../../issues/new?template=bug_report.yml) with your 3DS model, the app version, `/3ds/1080Snowboarding/log.txt` and a photo of the screen.

## Build it yourself

See [source/BUILD.txt](source/BUILD.txt). It needs your own ROM. Code made from the ROM is not in this repository.

## More 3DS ports

- [Beetle Adventure Racing! (N64)](https://github.com/MercuryUwU/beetle-adventure-racing-3ds)
- [Ogre Battle 64: Person of Lordly Caliber (N64)](https://github.com/MercuryUwU/ogre-battle-64-3ds)
- [Quest 64 (N64)](https://github.com/MercuryUwU/quest-64-3ds)
- [Blast Corps (N64)](https://github.com/MercuryUwU/blast-corps-3ds)
- [Hybrid Heaven (N64)](https://github.com/MercuryUwU/hybrid-heaven-3ds)
- [Chase H.Q. II (Genesis)](https://github.com/MercuryUwU/chase-hq-2-3ds)
- [007 The World Is Not Enough (N64)](https://github.com/MercuryUwU/007-the-world-is-not-enough-3ds)
- **1080 Snowboarding (N64)** ⬅ this repo
- [Super Robot Taisen 64 (N64)](https://github.com/MercuryUwU/super-robot-taisen-64-3ds)
- [Final Fantasy (NES)](https://github.com/MercuryUwU/final-fantasy-3ds)
- [Sonic The Hedgehog (Genesis)](https://github.com/MercuryUwU/sonic-the-hedgehog-3ds)
- [Sonic The Hedgehog 2 (Genesis)](https://github.com/MercuryUwU/sonic-the-hedgehog-2-3ds)
- [Metroid Zero Mission (GBA)](https://github.com/MercuryUwU/metroid-zero-mission-3ds)
- [Metroid Fusion (GBA)](https://github.com/MercuryUwU/metroid-fusion-3ds)
- [Digimon Rumble Arena (PS1)](https://github.com/MercuryUwU/digimon-rumble-arena-3ds)

## Credits and licenses

- 3DS port and testing: [MercuryUwU](https://github.com/MercuryUwU)
- [1080 Snowboarding: Recompiled](https://github.com/thebradshaw/1080-Snowboarding-decomp) by thebradshaw (GPL-3.0)
- Sound code from [mupen64plus-rsp-hle](https://github.com/mupen64plus/mupen64plus-rsp-hle) (GPL-2.0 or later); its source is in `source/rt64-3ds/0005-*.patch`
- [N64Recomp](https://github.com/N64Recomp/N64Recomp) (MIT) and [N64ModernRuntime](https://github.com/N64Recomp/N64ModernRuntime) (GPL-3.0) by Wiseguy and contributors
- [rt64-3ds](https://github.com/oneup03/rt64-3ds) by oneup03 (MIT), based on [RT64](https://github.com/rt64/rt64)
- OpenDSP, [devkitPro](https://github.com/devkitPro), libctru and citro3d
- Icon and banner: original artwork made for this project

License: GPL-3.0 (see LICENSE), following 1080 Snowboarding: Recompiled and N64ModernRuntime. Other licenses are in [licenses](licenses).

1080 Snowboarding is a trademark of its owners. This is a free fan project, not made, approved or supported by the game's publishers. Please don't ask for ROMs or share them.
