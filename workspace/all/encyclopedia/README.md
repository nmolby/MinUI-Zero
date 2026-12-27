# Star Trek handheld

This fan project adds two entries to the MinUI Zero home screen on the Anbernic
RG28XX with BaseOS 1.4.0. **Encyclopedia** includes a season-by-season episode
guide, short universe articles, ship and species records, labeled connections,
and separate Prime, Kelvin, and Mirror Universe timelines. **Missions** opens a
curated collection of your games in MinUI.

## Set up the card

1. Flash the RG28XX edition of [BaseOS 1.4.0](https://github.com/pvaibhav/BaseOS/releases/tag/v1.4.0)
   onto a spare microSD following the [BaseOS install guide](https://github.com/pvaibhav/BaseOS/wiki/BaseOS-Install-Guide).
   Boot the card once in TF1 so BaseOS can expand it, then shut down.
2. Extract the Star Trek frontend ZIP. Copy the contents, including the hidden
   `.system` folder, to the root of the visible `BASEOS` volume. On a Mac,
   **Command + Shift + .** shows hidden files in Finder.
3. Eject the card and boot with it in **TF1**, with TF2 empty.
4. To use the regular MinUI home screen, remove `trek-menu.txt` from the card
   and restart.

## Missions setup guide

Supply your own game files. The included `Collections/Missions.txt` expects
these two paths, relative to the card root.

- `Roms/3) Nintendo (FC)/Star Trek - 25th Anniversary.nes`
- `Roms/4) Super Nintendo (SUPA)/Star Trek - The Next Generation - Future's Past.sfc`

Edit `Collections/Missions.txt` to match the file names you actually use.
Each line begins with `/Roms/`. The system folder's tag selects the emulator.
The collection displays the games in file order as they become available.
Tap **M** to return from a game. Hold **M** for half a second and release it
to open MinArch's save and settings menu.

## Encyclopedia controls

- **Up / Down** moves through categories and titles, or scrolls an article.
- **Left / Right** jumps a page in a list or changes entry while reading.
- **L1 / R1** jumps alphabetically in a category.
- **A** opens an entry or its related entries, when available. **B** goes back.
  A tap of **M** returns to the home screen.

## Preview on a Mac

The native preview runs the illustrated home and handheld reader in a 640×480
window. Open Encyclopedia and pick **Enterprise-D** for the illustrated ship
article, or follow **Timelines** to **Prime**. Click a row or use the arrow
keys and **Return**. **Escape**
goes back, the scroll wheel scrolls articles, and **[ / ]** jump alphabetically
in a category. Build it from the repository root with Homebrew's SDL2,
SDL2_image, and SDL2_ttf libraries installed.

```sh
sh workspace/all/encyclopedia/build_macos_preview.sh "$PWD/releases/Star Trek Handheld Preview.app"
open "releases/Star Trek Handheld Preview.app"
```

The standalone browser preview uses the same catalog with a desktop layout.

```sh
python3 workspace/all/encyclopedia/preview.py releases/Star-Trek-Encyclopedia-Mac.html
open releases/Star-Trek-Encyclopedia-Mac.html
```

## Reference sources

Episode titles, numbering, and first-air dates are adapted from TVmaze's API
under [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/). The
episode guide follows the feed's numbering for double-length episodes. Plot
overviews were written for this project. [TVmaze API](https://www.tvmaze.com/api)

Supplemental ship, species, and character records use structured facts from
STAPI's Memory Alpha data. Registry records are formatted for this reader.
[STAPI attribution and terms](https://stapi.co/licensing) ·
[Memory Alpha copyright page](https://memory-alpha.fandom.com/wiki/Memory_Alpha:Copyrights) ·
[CC BY-NC 4.0](https://creativecommons.org/licenses/by-nc/4.0/)

In-universe dating covers selected events. The timelines use on-screen context
and franchise references, including dates from the official watch guide and
its overview of the Mirror Universe. [Watch guide](https://www.startrek.com/gallery/how-to-watch-every-star-trek-series-and-movie-in-the-right-order) ·
[Mirror Universe](https://www.startrek.com/news/evolution-mirror-universe)

Photo credits with source and license links are included in
`Encyclopedia photo credits.txt` at the root of the card. The reference text
contains spoilers across the screen franchise.

Home and ship artwork credits and font licenses are included with the assets
in `.system/res/trek/` on the card and `Contents/Resources/trek/` in the Mac app.

## Interface sounds

The build includes an original bridge-console startup cue and short sounds for
moving the cursor, opening a record, going back and loading a timeline or related
records. The menu sounds follow the handheld's volume setting. BaseOS plays
`startup_sound.wav` on TF1 during a cold boot at its own gain. This cue has been
mixed quieter for that path. Move or rename the file for a silent startup.

## Rebuild the frontend ZIP

From the MinUI Zero checkout, with the repository's `tg5040-toolchain` Docker
image available and Pillow installed for your local Python. The packager
converts the JPEG source artwork to PNG for the handheld's SDL_image build.

```sh
docker run --rm --platform linux/amd64 -v "$PWD/workspace:/root/workspace" \
  tg5040-toolchain bash -lc '
    . ~/.bashrc
    make -C /root/workspace/all/minui PLATFORM=h700 &&
    make -C /root/workspace/all/encyclopedia
  '
python3 workspace/all/encyclopedia/package.py \
  releases/MinUI-Zero-RG28XX-BaseOS-1.4.0-8a80093d-test.zip \
  releases/Star-Trek-RG28XX-BaseOS-1.4.0.zip
```

Edit `catalog.json` to change a lore overview, `episodes.json` for episodes,
and `timeline.json` for dated events. `relationships.json` stores labeled links
between entries. New photos need a matching JPEG under `portraits/` and a row
in `image-credits.json`. The build validates the records and generates the data
embedded in the reader binary.
