# Star Trek Handheld (RG28XX) — Setup & Iteration Guide

This branch (`feat/trek-handheld`) powers the custom **Star Trek LCARS** interface, embedded **2,204-entry Encyclopedia**, **Missions** game launcher, **LCARS power/charging screen**, **`WELCOME, BOB` boot intro**, and authentic **TrekCore LCARS sound effects** on the **Anbernic RG28XX** running **MinUI Zero BaseOS**.

---

## 1. Quick Start: Plug In Over USB-C

You don't need to eject the SD card or reflash anything. The RG28XX exposes **ADB (Android Debug Bridge)** over its USB-C port while booted.

### Install `adb`
- **macOS:** `brew install android-platform-tools`
- **Windows:** `winget install Google.PlatformTools`
- **Linux (Debian/Ubuntu):** `sudo apt install adb`

### Connect to the handheld
1. Turn on the RG28XX and wait until the Star Trek menu appears.
2. Plug a **data-capable USB-C cable** between the RG28XX and your computer.
3. Run:
   ```sh
   adb devices
   ```
   You should see a device ID followed by `device` (for example, `3c00103d7112c791cd3	device`).

The SD card is mounted inside the handheld at **`/mnt/mmc`**. You now have full shell access with `adb shell` and file transfer with `adb push` / `adb pull`.

---

## 2. Clone the Repo

```sh
git clone https://github.com/nmolby/MinUI-Zero.git
cd MinUI-Zero
git checkout feat/trek-handheld
```

---

## 3. Where Everything Lives (for you & your coding agent)

| Path | What it controls |
|---|---|
| `workspace/all/common/trek_home.h` | LCARS colors/frame, Home screen cards, 16-slot PNG image cache, footer battery badge, `POWER STATUS` charging screen, and `WELCOME, BOB` boot intro |
| `workspace/all/common/trek_sound.h` | Shared ALSA audio player (48 kHz 16-bit stereo WAV) with software volume scaling for BaseOS |
| `workspace/all/minui/minui.c` | Main launcher, Missions screen, one-shot welcome screen (`/tmp/trek-welcomed`), and `Encyclopedia_run()` handoff |
| `workspace/all/minui/makefile` | Links `encyclopedia.c` directly into `minui.elf` on `h700` (`-DTREK_EMBEDDED`) so Home ↔ Encyclopedia is instant (same process, zero hitch) |
| `workspace/all/encyclopedia/encyclopedia.c` | Full Encyclopedia UI (Database, Episodes, Timelines, Trivia Quiz, Bookmarks) — works both embedded in `minui.elf` and standalone |
| `workspace/all/encyclopedia/art/sound/` | 5 LCARS WAV cues: `boot.wav`, `move.wav`, `open.wav`, `back.wav`, `scan.wav` |
| `workspace/all/encyclopedia/Missions.txt` | Ordered list of game paths shown in the **Missions** tab (`/Roms/...`) |
| `skeleton/SYSTEM/h700/paks/MinUI.pak/launch.sh` | Launcher loop (skips global `sync` when exiting `Encyclopedia.pak`) |

*(Note: copyrighted commercial ROMs are **not** stored in git. Only source code, UI assets, and metadata live in this repo.)*

---

## 4. Rebuild & Deploy Over USB-C

> **Tip:** To protect the SD card's write lifespan, batch your edits and push when you're ready to test.

### Build the launcher (Docker)
With Docker running and the repo's `tg5040-toolchain` image available:
```sh
docker run --rm --platform linux/amd64 -v "$PWD/workspace:/root/workspace" tg5040-toolchain \
  bash -lc 'make -C /root/workspace/all/minui PLATFORM=h700'
```
The compiled binary lands at `workspace/all/minui/build/h700/minui.elf` (~1.4 MB, includes the entire embedded Encyclopedia).

### Push & relaunch on the RG28XX
Always write to a `.new` temp file first and `mv` it into place so you never overwrite a running binary:
```sh
adb push workspace/all/minui/build/h700/minui.elf /mnt/mmc/.system/h700/bin/minui.elf.new
adb shell '
  chmod 755 /mnt/mmc/.system/h700/bin/minui.elf.new
  mv /mnt/mmc/.system/h700/bin/minui.elf.new /mnt/mmc/.system/h700/bin/minui.elf
  sync
  killall -9 minui.elf 2>/dev/null || true
'
```
`MinUI.pak/launch.sh` automatically restarts the new `minui.elf` within a second.

To preview the `WELCOME, BOB` boot intro again without rebooting:
```sh
adb shell 'rm -f /tmp/trek-welcomed && killall -9 minui.elf 2>/dev/null || true'
```

### Push a sound update
All WAVs must be **48 kHz, stereo, signed 16-bit PCM (`pcm_s16le`)**:
```sh
adb push workspace/all/encyclopedia/art/sound/boot.wav /mnt/mmc/.system/res/trek/sound/boot.wav
```

### Adding or editing games
1. Copy the ROM into `/mnt/mmc/Roms/<system folder>/` (e.g., `adb push "My Game.sfc" "/mnt/mmc/Roms/4) Super Nintendo (SUPA)/"`).
2. Add its path to `/mnt/mmc/Collections/Missions.txt` (starting with `/Roms/...`).
3. Keep `workspace/all/encyclopedia/Missions.txt` in sync if you want it tracked in git.

### Custom controller mappings
Per-system controller bindings live on the SD card:
- PlayStation: `/mnt/mmc/.userdata/h700/PS-pcsx_rearmed/minarch.cfg` (`A` = Cross/×, `B` = Circle/○)
- Sega Genesis: `/mnt/mmc/.userdata/h700/MD-picodrive/minarch.cfg` (`Y–B–A` = `A–B–C` left-to-right)
- NES, SNES, GBA: default 1:1 Nintendo layout

---

## 5. Deep Dive: Everything Learned About Running the RG28XX

### Live environment variables (set automatically by `MinUI.pak/launch.sh`)
```sh
BASEOS_DEVICE=rg28xx
DEVICE=rg28xx-h
ZERO_H700_BASEOS=1
ZERO_H700_FB=1
SDL_VIDEODRIVER=dummy
SDL_AUDIODRIVER=alsa
MINARCH_PANEL_FPS=59.9777
ZERO_AUDIO_SERVO=1
```
- The RG28XX has a **physically rotated `480×640` portrait panel**. `DEVICE=rg28xx-h` sets `h700_rotate = 270`, turning `640×480` frames upright. If you ever launch an emulator manually via `adb shell` and forget `DEVICE=rg28xx-h` / `ZERO_H700_FB=1`, the game will render **sideways** on the screen.
- You can inspect the running launcher's exact env with:
  ```sh
  adb shell 'tr "\0" "\n" < /proc/$(pidof minui.elf)/environ'
  ```

### Capturing screenshots over USB-C
The raw framebuffer (`/dev/fb0`) is `480×640` `bgr0` (rotated portrait). On your Mac/PC, convert it to an upright `640×480` PNG with `ffmpeg`:
```sh
ffmpeg -hide_banner -loglevel error -y -f rawvideo -pixel_format bgr0 -video_size 480x640 \
  -i screen.bgra -vf transpose=clock -frames:v 1 screen.png
```
*(Note: games running through the DE hardware scaler layer aren't on fb0 page 0 — fb0 captures are for `minui.elf`, `Encyclopedia`, charging screen, and welcome screen.)*

### Installed emulator paks & ROM folders
All 15 emulator paks ship under `/mnt/mmc/.system/h700/paks/Emus/`:
`FC.pak`, `GB.pak`, `GBA.pak`, `GBC.pak`, `GG.pak`, `MD.pak`, `MGBA.pak`, `P8.pak`, `PCE.pak`, `PS.pak`, `SFC.pak`, `SGB.pak`, `SMS.pak`, `SUPA.pak`, `VB.pak`.

Pre-created folders under `/mnt/mmc/Roms/`:
- `1) Game Boy Color (GBC)`
- `2) Game Boy Advance (GBA)` — contains `Tetris.gba` (Apotris v4.2.0, free homebrew)
- `3) Nintendo (FC)` — contains `Star Trek - 25th Anniversary.nes`
- `4) Super Nintendo (SUPA)` — contains `Future's Past.sfc`, `DS9 - Crossroads of Time.sfc`, `Starfleet Academy.smc`
- `5) Sega Genesis (MD)` — contains `TNG - Echoes from the Past.gen`
- `6) PlayStation (PS)` — contains `Star Trek - Invasion.cue` + `.bin` (runs at **60 fps / 48°C** on `pcsx_rearmed`'s built-in HLE BIOS — no Sony BIOS file is required to boot, though placing `scph5501.bin` or `psxonpsp660.bin` in `/mnt/mmc/Bios/PS/` improves compatibility/saves)

Emulator logs are written to `/mnt/mmc/.userdata/h700/logs/<TAG>.txt` (e.g., `PS.txt`, `GBA.txt`, `SUPA.txt`, `FC.txt`, `MD.txt`), and launcher logs to `/mnt/mmc/.userdata/h700/logs/launch.txt`.

### Current card-root flags & state
- `/mnt/mmc/trek-menu.txt` — enables the custom Star Trek Home screen (locks Home to `Encyclopedia` + `Missions`, so any game you want easily launchable must be listed in `/mnt/mmc/Collections/Missions.txt` with an exact filename match).
- `/tmp/trek-welcomed` — created in RAM after the `WELCOME, BOB` intro plays once per power-on (automatically clears on reboot; delete it to replay immediately).

### Gotchas & lessons learned (for coding agents)
1. **PNG artwork only on H700:** The split H700 `libSDL2_image-2.0.so.0` supports PNG, **not** JPEG. Keep `.jpg` sources for desktop previews; `Trek_image()` automatically checks `.png` first and falls back to `.jpg`. `package.py` converts all `.jpg` assets to PNG using Pillow (and pre-scales `home-carina.png` and `home-earthrise.png` to `260×198`).
2. **Image cache:** `Trek_image()` holds a 16-slot LRU cache of converted, pre-scaled `SDL_Surface*` entries. Keep it — uncached PNG decoding on every card switch causes noticeable stutter.
3. **Single audio handle:** `minui.c` and `encyclopedia.c` are separate translation units. When `TREK_EMBEDDED` is defined, `trekSound` is shared via `extern` (`#define TREK_SOUND_IMPL` in `minui.c`). Reverting it to `static` silently breaks all audio inside Encyclopedia (`Device or resource busy` on ALSA `hw:0,0`).
4. **BaseOS volume scaling:** Under `ZERO_H700_BASEOS=1`, opening ALSA PCM locks the codec gain at a fixed level. `trek_sound.h` intentionally skips `SetVolume(GetVolume())` and scales WAV samples in software via `SDL_MixAudioFormat` instead.
5. **Authentic LCARS audio specs:** All 5 WAVs (`boot`, `move`, `open`, `back`, `scan`) are sourced from TrekCore, trimmed of silence, normalized to `0.65` peak, and encoded as **48 kHz, stereo, signed 16-bit PCM (`pcm_s16le`)**. `trek_sound.h` rejects any clip that doesn't match `48000 / 2ch / AUDIO_S16LSB`.
6. **Never run `kill -STOP $(pidof sh)` over ADB** — it freezes the ADB shell itself! If you ever need to pause the launch loop manually, find its exact PID first (`ps | grep MinUI.pak/launch.sh`).
7. **Always use `killall -9` when replacing running UI binaries** — older standalone `encyclopedia.elf` processes can ignore `SIGTERM`. Always stage new binaries as `.new` and `mv` atomically into place.
8. **Protect the SD card's write lifespan:** Batch edits locally (and preview on macOS with `sh workspace/all/encyclopedia/build_macos_preview.sh`) instead of pushing after every single tweak.
9. **Local macOS preview:** `sh workspace/all/encyclopedia/build_macos_preview.sh` builds a 640×480 desktop preview app without needing the handheld or Docker.
10. **Full release ZIP packaging:** With `tg5040-toolchain` and local Pillow installed:
    ```sh
    python3 workspace/all/encyclopedia/package.py \
      releases/MinUI-Zero-RG28XX-BaseOS-1.4.0-8a80093d-test.zip \
      releases/Star-Trek-RG28XX-BaseOS-1.4.0-Device-Tested.zip
    ```
    Note: `package.py` does not overwrite `MinUI.pak/launch.sh`; deploy `skeleton/SYSTEM/h700/paks/MinUI.pak/launch.sh` separately if you change it.

### Quick verification commands
```sh
# Check device connection and free SD card space
adb devices
adb shell 'cat /mnt/mmc/.system/h700/board && df -h /mnt/mmc'

# Check running UI process (Home and Encyclopedia share ONE minui.elf PID)
adb shell 'ps | grep -E "minui|encyclopedia|MinUI" | grep -v grep'

# Check live battery percentage & charging state / emulator logs
adb shell 'tail -n 30 /mnt/mmc/.userdata/h700/logs/launch.txt'
adb shell 'tail -n 30 /mnt/mmc/.userdata/h700/logs/PS.txt'

# Check installed Missions list and controller overrides
adb shell 'cat /mnt/mmc/Collections/Missions.txt'
adb shell 'grep "^bind " /mnt/mmc/.userdata/h700/PS-pcsx_rearmed/minarch.cfg'
adb shell 'grep "^bind " /mnt/mmc/.userdata/h700/MD-picodrive/minarch.cfg'
```
