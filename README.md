# Welcome, Bob — Star Trek Handheld (RG28XX)

Your personal **Starfleet PADD**: an Anbernic RG28XX running a custom **Star Trek LCARS** interface built on **MinUI Zero** (branch `feat/trek-handheld`).

Everything on this handheld — the **`WELCOME, BOB`** boot intro, **Home** screen, **2,204-entry Star Trek Encyclopedia**, **Missions** game launcher, **LCARS charging screen**, and authentic **TNG/LCARS sound effects** — is open for you to customize over a single **USB-C cable** using your coding agent.

---

## Quick Start (Plug In & Go)

You **do not** need to eject the SD card or reflash anything.

### 1. Install `adb` (Android Debug Bridge)
- **macOS:** `brew install android-platform-tools`
- **Windows:** `winget install Google.PlatformTools`
- **Linux (Debian/Ubuntu):** `sudo apt install adb`

### 2. Clone this repo
```sh
git clone https://github.com/nmolby/MinUI-Zero.git
cd MinUI-Zero
git checkout feat/trek-handheld
```

### 3. Connect your RG28XX
1. Turn the handheld on and wait until the **Star Trek** menu appears.
2. Plug a **data-capable USB-C cable** between the handheld and your computer.
3. Verify it connects:
   ```sh
   adb devices
   ```
   You should see a device ID followed by `device` (e.g., `3c00103d7112c791cd3	device`).

The SD card is mounted inside the handheld at **`/mnt/mmc`**. You now have full shell access via `adb shell` and file transfer via `adb push` / `adb pull`.

### 4. Hand this repo to your coding agent
Tell your agent:
> "Read `README.md` and `docs/trek-handheld-guide.md`. My RG28XX is plugged in over USB-C and reachable via `adb`."

---

## What's on Your Handheld Right Now

- **Boot intro:** LCARS **`WELCOME, BOB`** screen with an animated gold → cyan progress bar and the iconic TNG commbadge chirp (plays once per power-on; press any button to skip).
- **Home screen:** Two-card LCARS menu (**Encyclopedia** + **Missions**) with a compact footer battery bar (`CHG 85%`) — no overlap with `LCARS 47`.
- **Encyclopedia (instant, built into `minui.elf`):** 2,204 entries covering characters, ships, places, species, technology, factions, episodes (14 series / 975 episodes), timelines (Prime, Kelvin, Mirror), trivia quiz, and bookmarks. Switching between **Home ↔ Encyclopedia** happens in-process with zero hitch or reload.
- **LCARS Charging Screen:** Full-screen `POWER STATUS` view with a 20-segment color-coded bar (crimson ≤ 20%, gold 21–79%, cyan ≥ 80% / full).
- **LCARS Sound Effects:** Authentic TNG/LCARS cues (`boot`, `move`, `open`, `back`, `scan`) sourced from TrekCore and normalized to 48 kHz 16-bit stereo PCM.
- **Installed Games (in `Missions`):**
  - *Star Trek: 25th Anniversary* (NES)
  - *Star Trek: The Next Generation – Future's Past* (SNES)
  - *Star Trek: Deep Space Nine – Crossroads of Time* (SNES)
  - *Star Trek: Starfleet Academy – Starship Bridge Simulator* (SNES)
  - *Star Trek: The Next Generation – Echoes from the Past* (Sega Genesis)
  - *Star Trek: Invasion* (PlayStation — runs at 60 fps on the built-in HLE BIOS)
  - *Tetris* (Apotris v4.2.0, free GBA homebrew)
- **Natural Controller Layout:**
  - **PlayStation:** `A` = Cross (× confirm), `B` = Circle (○ back), `X` = Triangle (△), `Y` = Square (□)
  - **Sega Genesis:** `Y–B–A` = `A–B–C` left-to-right (matches a real Genesis pad), `X` = Y, `L1` = X, `R1` = Z
  - **NES / SNES / GBA:** 1:1 Nintendo layout matching the printed buttons

*(Commercial ROMs are **not** stored in git — only source code, UI assets, audio cues, and metadata.)*

---

## Map of the Code (for Bob's Agent)

| File / Folder | Purpose |
|---|---|
| `workspace/all/common/trek_home.h` | LCARS theme colors/frame, Home cards, 16-slot PNG image cache, footer battery badge, `POWER STATUS` charging screen, and `WELCOME, BOB` intro |
| `workspace/all/common/trek_sound.h` | Shared ALSA audio player (`48 kHz`, stereo, `S16LE`) with software volume scaling for BaseOS |
| `workspace/all/minui/minui.c` | Main launcher, Missions screen, one-shot welcome screen (`/tmp/trek-welcomed`), and `Encyclopedia_run()` handoff |
| `workspace/all/minui/makefile` | Compiles `encyclopedia.c` directly into `minui.elf` on `h700` (`-DTREK_EMBEDDED`) |
| `workspace/all/encyclopedia/encyclopedia.c` | Full Encyclopedia UI (also still builds standalone and for macOS preview) |
| `workspace/all/encyclopedia/art/sound/` | 5 LCARS WAV cues (`boot.wav`, `move.wav`, `open.wav`, `back.wav`, `scan.wav`) |
| `workspace/all/encyclopedia/Missions.txt` | Ordered list of games displayed in the **Missions** tab (`/Roms/...`) |
| `skeleton/SYSTEM/h700/paks/MinUI.pak/launch.sh` | Launcher loop (exports RG28XX env vars; skips global `sync` after `Encyclopedia.pak`) |
| `docs/trek-handheld-guide.md` | Full technical playbook, gotchas, and verification commands |

---

## Building & Deploying Updates Over USB-C

> **SD card tip:** Batch edits locally before pushing so the SD card sees fewer writes.

### Rebuild `minui.elf` (Docker)
With Docker running and the `tg5040-toolchain` image available:
```sh
docker run --rm --platform linux/amd64 -v "$PWD/workspace:/root/workspace" tg5040-toolchain \
  bash -lc 'make -C /root/workspace/all/minui PLATFORM=h700'
```
Output: `workspace/all/minui/build/h700/minui.elf` (~1.4 MB, includes the embedded Encyclopedia).

### Deploy atomically to the RG28XX
Always push to a `.new` temp file and `mv` it into place, then kill the old process so `launch.sh` restarts the new binary cleanly:
```sh
adb push workspace/all/minui/build/h700/minui.elf /mnt/mmc/.system/h700/bin/minui.elf.new
adb shell '
  chmod 755 /mnt/mmc/.system/h700/bin/minui.elf.new
  mv /mnt/mmc/.system/h700/bin/minui.elf.new /mnt/mmc/.system/h700/bin/minui.elf
  sync
  killall -9 minui.elf 2>/dev/null || true
'
```

### Common quick tasks
```sh
# Replay the "WELCOME, BOB" boot intro without rebooting
adb shell 'rm -f /tmp/trek-welcomed && killall -9 minui.elf 2>/dev/null || true'

# Push a replacement LCARS sound (must be 48 kHz, stereo, signed 16-bit PCM)
adb push workspace/all/encyclopedia/art/sound/boot.wav /mnt/mmc/.system/res/trek/sound/boot.wav

# Check device connection, board ID, and free SD space
adb devices
adb shell 'cat /mnt/mmc/.system/h700/board && df -h /mnt/mmc'

# Add a game: push ROM to /mnt/mmc/Roms/<folder>/, then append its path to /mnt/mmc/Collections/Missions.txt
adb shell 'cat /mnt/mmc/Collections/Missions.txt'

# Inspect live logs
adb shell 'tail -n 30 /mnt/mmc/.userdata/h700/logs/launch.txt'
adb shell 'tail -n 30 /mnt/mmc/.userdata/h700/logs/PS.txt'
```

### Capture an upright screenshot (macOS / Linux)
The RG28XX panel is physically rotated `480×640` portrait (`bgr0`):
```sh
ffmpeg -hide_banner -loglevel error -y -f rawvideo -pixel_format bgr0 -video_size 480x640 \
  -i screen.bgra -vf transpose=clock -frames:v 1 screen.png
```

### Critical rules for coding agents
1. **PNG only on H700:** `libSDL2_image-2.0.so.0` on the handheld supports PNG, **not** JPEG. Keep `.jpg` sources for desktop previews; `Trek_image()` automatically checks `.png` first and falls back to `.jpg`.
2. **Do not make `trekSound` static again:** `minui.c` and `encyclopedia.c` are separate translation units. Under `TREK_EMBEDDED`, `trekSound` is shared via `extern` (`#define TREK_SOUND_IMPL` in `minui.c`). Making it `static` breaks all sound inside Encyclopedia (`Device or resource busy` on ALSA `hw:0,0`).
3. **Keep software volume scaling under `ZERO_H700_BASEOS=1`:** BaseOS locks ALSA codec gain while PCM is open, so `trek_sound.h` scales cues with `SDL_MixAudioFormat` instead of calling `SetVolume()`.
4. **Never run `kill -STOP $(pidof sh)` over ADB** — it freezes the ADB shell itself. Target `minui.elf` (or the exact `MinUI.pak/launch.sh` PID) instead.
5. **Keep `DEVICE=rg28xx-h` and `ZERO_H700_FB=1`** when testing emulators manually via `adb shell`, or games render sideways on the `480×640` panel. (The normal launcher sets both automatically.)
6. **Keep the 16-slot LRU image cache in `Trek_image()`** and pre-scale home card PNGs (`home-carina.png`, `home-earthrise.png`) to `260×198`.
7. **List every launchable game in `/mnt/mmc/Collections/Missions.txt`:** `trek-menu.txt` keeps the Home screen locked to just **Encyclopedia** and **Missions**.

For deeper notes and controller config paths, see [docs/trek-handheld-guide.md](docs/trek-handheld-guide.md).

---

*Built on [MinUI Zero](https://github.com/dladukedev/MinUI-Zero), a fork of [shauninman/MinUI](https://github.com/shauninman/MinUI). Live long and prosper, Bob.*
