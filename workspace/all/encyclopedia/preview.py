"""Export a portable Mac/browser preview using the handheld catalog and links."""

import argparse
from base64 import b64encode
import json
from pathlib import Path

from build_catalog import ROOT, CATEGORIES, build_index


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()

    rows, photos, series, seasons, connections, timelines, _ = build_index()
    for row, links in zip(rows, connections):
        row["links"] = links
        row.pop("related", None)

    photos_by_category = {}
    for (category, name), photo in photos.items():
        image = (ROOT / "portraits" / photo["image"]).read_bytes()
        photo["data"] = "data:image/jpeg;base64," + b64encode(image).decode("ascii")
        photo.pop("url", None)
        photos_by_category.setdefault(category, {})[name] = photo
    data = dict(
        rows=rows, photos=photos_by_category, timelines=timelines, categories=CATEGORIES,
        shows=[dict(name=show["name"], seasons=list(show_seasons))
               for show, show_seasons in zip(series, seasons)],
    )
    # The data lives inside a script element. Escaping '<' keeps record text inert.
    payload = json.dumps(data, ensure_ascii=False, separators=(",", ":")).replace("<", "\\u003c")
    template = (ROOT / "preview.html").read_text(encoding="utf-8")
    args.output.write_text(template.replace("{{CATALOG}}", payload), encoding="utf-8")
    print(args.output.resolve())


if __name__ == "__main__":
    main()
