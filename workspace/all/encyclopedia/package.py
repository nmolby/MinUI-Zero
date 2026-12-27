"""Add the handheld gift frontend to the matching BaseOS 1.4.0 test ZIP."""

import argparse
from io import BytesIO
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile

from PIL import Image

from build_catalog import ROOT, load_catalog

SYSTEM = ".system/h700"
LAUNCHER = f"{SYSTEM}/bin/minui.elf"
PAK = f"{SYSTEM}/paks/Encyclopedia.pak"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("base_zip", type=Path)
    parser.add_argument("output_zip", type=Path)
    args = parser.parse_args()
    if args.base_zip.resolve() == args.output_zip.resolve():
        parser.error("Choose a different output ZIP.")

    _, photos = load_catalog()
    credits = [
        "Encyclopedia photo credits",
        "Images resized for the RG28XX display.",
        "",
    ]
    for photo in photos.values():
        credits.extend((photo["name"], photo["credit"], photo["license"], photo["source"], ""))

    files = {
        LAUNCHER: (ROOT.parent / "minui/build/h700/minui.elf", 0o755),
        f"{PAK}/encyclopedia.elf": (ROOT / "build/h700/encyclopedia.elf", 0o755),
        f"{PAK}/launch.sh": (ROOT / "launch.sh", 0o755),
        "Collections/Missions.txt": (ROOT / "Missions.txt", 0o644),
        "Star Trek setup.md": (ROOT / "README.md", 0o644),
        "startup_sound.wav": (ROOT / "art/sound/boot.wav", 0o644),
    }
    for cue in ("move", "open", "back", "scan"):
        files[f".system/res/trek/sound/{cue}.wav"] = (ROOT / "art/sound" / f"{cue}.wav", 0o644)
    for filename in (
        "home-carina.jpg", "home-earthrise.jpg", "enterprise-d.jpg", "Artwork.txt",
        "home-card-database.jpg", "home-card-episodes.jpg",
        "home-card-timelines.jpg", "home-card-quiz.jpg",
        "db-people.jpg", "db-ships.jpg", "db-places.jpg",
        "db-species.jpg", "db-technology.jpg", "db-factions.jpg",
        "db-culture.jpg", "db-events.jpg", "db-series.jpg",
        "BarlowCondensed-SemiBold.ttf", "Barlow-OFL.txt",
        "AtkinsonHyperlegible-Regular.ttf", "Atkinson-OFL.txt",
    ):
        files[f".system/res/trek/{filename}"] = (ROOT / "art" / filename, 0o644)
    for photo in photos.values():
        filename = photo["image"]
        files[f"{PAK}/portraits/{filename}"] = (ROOT / "portraits" / filename, 0o644)
    ep_images_path = ROOT / "episode-images.json"
    if ep_images_path.is_file():
        import json
        for filename in set(json.loads(ep_images_path.read_text(encoding="utf-8")).values()):
            files[f"{PAK}/portraits/{filename}"] = (ROOT / "portraits" / filename, 0o644)

    # The handheld's SDL_image has PNG support. Keep the JPEG sources for the desktop builds.
    home_card_size = (260, 198)
    home_cards = {".system/res/trek/home-carina.jpg", ".system/res/trek/home-earthrise.jpg"}
    additions = {}
    for name, (path, mode) in files.items():
        if name.endswith(".jpg"):
            encoded = BytesIO()
            with Image.open(path) as image:
                rgb = image.convert("RGB")
                if name in home_cards and rgb.size != home_card_size:
                    rgb = rgb.resize(home_card_size, Image.Resampling.LANCZOS)
                rgb.save(encoded, format="PNG", compress_level=2)
            additions[name[:-4] + ".png"] = (encoded.getvalue(), mode)
        else:
            additions[name] = (path.read_bytes(), mode)
    additions["trek-menu.txt"] = (b"", 0o644)
    additions["Encyclopedia photo credits.txt"] = ("\n".join(credits).encode("utf-8"), 0o644)

    with ZipFile(args.base_zip) as base:
        if not {LAUNCHER, "System/launch_frontend.sh", f"{SYSTEM}/board"}.issubset(base.namelist()):
            parser.error("Expected the RG28XX BaseOS 1.4.0 development frontend ZIP.")
        if base.read(f"{SYSTEM}/board").strip() != b"rg28xx-h":
            parser.error("This ZIP targets a different handheld.")
        with ZipFile(args.output_zip, "w", compression=ZIP_DEFLATED) as output:
            for item in base.infolist():
                if item.filename not in additions:
                    output.writestr(item, base.read(item))
            for name, (data, mode) in additions.items():
                output.writestr(name, data)
                output.getinfo(name).external_attr = (0o100000 | mode) << 16
    print(args.output_zip)


if __name__ == "__main__":
    main()
