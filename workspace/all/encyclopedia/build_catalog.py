"""Validate the source records and generate the data table for the offline reader."""

from collections import Counter, defaultdict
from itertools import combinations
import json
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parent
CATEGORIES = ("People", "Ships", "Places", "Species", "Technology", "Factions",
              "Culture", "Events", "Series & Films")


def read(name):
    return json.loads((ROOT / name).read_text(encoding="utf-8"))


def validate_text(value, limit):
    if not value.strip() or len(value.encode("utf-8")) > limit or any(ord(char) < 32 for char in value):
        raise ValueError(f"Invalid catalog text: {value!r}")


def validate_details(row):
    if "details" not in row:
        return
    details = row["details"]
    if not isinstance(details, list) or not 1 <= len(details) <= 8:
        raise ValueError(f"Invalid paragraphs for {row['name']}")
    for paragraph in details:
        validate_text(paragraph, 1400)


def load_catalog():
    curated = read("catalog.json")
    curated_keys = {(row["category"], row["name"]) for row in curated}
    articles = curated + read("registry.json")
    photos = read("image-credits.json")
    keys = {(row["category"], row["name"]) for row in articles}
    if len(keys) != len(articles) or {row["category"] for row in articles} != set(CATEGORIES):
        raise ValueError("Check for duplicate entries or missing/invalid categories.")
    for row in articles:
        row["_curated"] = (row["category"], row["name"]) in curated_keys
        validate_text(row["name"], 124)
        validate_text(row["summary"], 360)
        validate_details(row)
        if "source" in row and not row["source"].startswith("https://"):
            raise ValueError(f"Invalid reference for {row['name']}")
    photo_by_key = {}
    for photo in photos:
        name, filename = photo["name"], photo["image"]
        cat = photo.get("category")
        matches = [row for row in articles if row["name"] == name and (cat is None or row["category"] == cat)]
        if len(matches) != 1:
            raise ValueError(f"Photo must match one unique article: {name} ({cat})")
        key = (matches[0]["category"], name)
        if key in photo_by_key:
            raise ValueError(f"Duplicate photo entry: {name} ({matches[0]['category']})")
        if not filename.endswith(".jpg") or Path(filename).name != filename:
            raise ValueError(f"Invalid portrait filename: {filename}")
        if not (ROOT / "portraits" / filename).is_file():
            raise ValueError(f"Missing portrait: {filename}")
        photo_by_key[key] = photo
    return articles, photo_by_key


def resolve(rows, name, category=None):
    hits = [i for i, row in enumerate(rows) if row["name"] == name
            and (category is None or category == row["category"])]
    if len(hits) != 1:
        raise ValueError(f"Reference needs a unique record: {name}, {category}")
    return hits[0]


def c_string(value):
    return json.dumps(value, ensure_ascii=False) if value else "NULL"


def c_row(*fields):
    return "\t{" + ", ".join(map(str, fields)) + "},"


def build_index():
    catalog, photos = load_catalog()
    catalog.sort(key=lambda row: (CATEGORIES.index(row["category"]), row["name"].casefold()))
    episode_data = read("episodes.json")
    series = episode_data["series"]
    episodes = []
    seasons_by_show = []
    for show_id, show in enumerate(series):
        seasons = sorted({row["season"] for row in show["episodes"]})
        if not seasons or any(s < 0 or s > 99 for s in seasons):
            raise ValueError(f"Invalid seasons for {show['name']}")
        seasons_by_show.append(seasons)
        episode_keys = set()
        for row in show["episodes"]:
            key = (row["season"], row["episode"])
            if key in episode_keys:
                raise ValueError(f"Duplicate episode number: {show['name']} {key}")
            episode_keys.add(key)
            validate_text(row["name"], 160)
            if row.get("summary"):
                validate_text(row["summary"], 360)
            validate_details(row)
            episodes.append(dict(row, category="Episodes", show=show_id))
    rows = catalog + episodes

    links = defaultdict(Counter)
    labels = {}
    for entry in read("relationships.json"):
        if len(entry) == 5:
            source, label, target, reverse, tier = entry
        else:
            source, label, target, reverse = entry
            tier = 3
        weight = {3: 120, 2: 80, 1: 40}.get(tier, 80)
        a, b = resolve(catalog, source), resolve(catalog, target)
        links[a][b] += weight
        links[b][a] += weight
        labels[a, b], labels[b, a] = label, reverse
    for group in read("connections.json"):
        ids = [resolve(catalog, *name) if isinstance(name, list) else resolve(catalog, name) for name in group]
        for a, b in combinations(ids, 2):
            links[a][b] += 50
            links[b][a] += 50
    unique_names = {row["name"]: i for i, row in enumerate(catalog)
                    if sum(other["name"] == row["name"] for other in catalog) == 1}
    for i, row in enumerate(catalog):
        for name in row.get("related", ()):
            target = unique_names.get(name)
            if target is not None and target != i:
                links[i][target] += 35
                links[target][i] += 1

    # Match literal, unambiguous curated names + common short aliases (case-sensitive for short/common words).
    names = Counter(row["name"].casefold() for row in catalog)
    patterns = [
        (i, re.compile(r"(?<!\w)" + re.escape(row["name"]) + r"(?!\w)"))
        for i, row in enumerate(catalog)
        if row.get("_curated") and len(row["name"]) > 3 and names[row["name"].casefold()] == 1
    ]
    SHORT_ALIASES = {
        "Kirk": "James T. Kirk", "McCoy": "Leonard McCoy", "Scotty": "Montgomery Scott",
        "Uhura": "Nyota Uhura", "Sulu": "Hikaru Sulu", "Chekov": "Pavel Chekov",
        "Pike": "Christopher Pike", "Picard": "Jean-Luc Picard", "Riker": "William Riker",
        "La Forge": "Geordi La Forge", "Geordi": "Geordi La Forge", "Data": "Data",
        "Worf": "Worf", "Beverly": "Beverly Crusher", "Troi": "Deanna Troi",
        "Guinan": "Guinan", "Sisko": "Benjamin Sisko", "Kira": "Kira Nerys",
        "Odo": "Odo", "Bashir": "Julian Bashir", "O'Brien": "Miles O'Brien",
        "Quark": "Quark", "Nog": "Nog", "Garak": "Elim Garak", "Dukat": "Dukat",
        "Damar": "Damar", "Weyoun": "Weyoun", "Janeway": "Kathryn Janeway",
        "Chakotay": "Chakotay", "Tuvok": "Tuvok", "Torres": "B'Elanna Torres",
        "Paris": "Tom Paris", "Neelix": "Neelix", "Seven": "Seven of Nine",
        "Archer": "Jonathan Archer", "T'Pol": "T'Pol", "Tucker": "Charles Tucker III",
        "Trip": "Charles Tucker III", "Reed": "Malcolm Reed", "Sato": "Hoshi Sato",
        "Phlox": "Phlox", "Shran": "Shran", "Burnham": "Michael Burnham",
        "Saru": "Saru", "Stamets": "Paul Stamets", "Culber": "Hugh Culber",
        "Tilly": "Sylvia Tilly", "Lorca": "Gabriel Lorca", "Georgiou": "Philippa Georgiou",
        "Mariner": "Beckett Mariner", "Boimler": "Brad Boimler", "Tendi": "D'Vana Tendi",
        "Rutherford": "Sam Rutherford", "Freeman": "Carol Freeman", "Ransom": "Jack Ransom",
    }
    by_curated_name = {row["name"]: i for i, row in enumerate(catalog) if row.get("_curated")}
    for alias, full in SHORT_ALIASES.items():
        if full in by_curated_name:
            patterns.append((by_curated_name[full], re.compile(r"(?<!\w)" + re.escape(alias) + r"(?!\w)")))

    for i, row in enumerate(rows):
        is_episode = "show" in row
        haystack = row.get("summary", "")
        if is_episode and row.get("details"):
            haystack = haystack + " " + " ".join(row["details"])
        for target, match in patterns:
            if target != i and match.search(haystack):
                weight = 10
                links[i][target] += weight
                if not is_episode:
                    links[target][i] += 2

    # Connect every episode to its series overview AND previous/next episode in the same show.
    ep_offset = len(catalog)
    for idx, row in enumerate(episodes):
        i = ep_offset + idx
        title = series[row["show"]]["name"].casefold() + " ("
        matching = [j for j, article in enumerate(catalog) if article["category"] == "Series & Films"
                    and article["name"].casefold().removeprefix("star trek: ").startswith(title)]
        if len(matching) == 1:
            links[i][matching[0]] += 5
        if idx > 0 and episodes[idx - 1]["show"] == row["show"]:
            links[i][ep_offset + idx - 1] += 40
            labels[i, ep_offset + idx - 1] = "Previous"
        if idx + 1 < len(episodes) and episodes[idx + 1]["show"] == row["show"]:
            links[i][ep_offset + idx + 1] += 40
            labels[i, ep_offset + idx + 1] = "Next"

    connections = []
    for i in range(len(rows)):
        items = []
        for j, weight in links[i].most_common(14):
            strength = 3 if weight >= 100 else (2 if weight >= 35 else 1)
            items.append((j, labels.get((i, j)), strength))
        connections.append(items)
    popularity = []
    for i, row in enumerate(rows):
        is_episode = "show" in row
        has_photo = (not is_episode) and ((row["category"], row["name"]) in photos)
        score = (1000 if row.get("_curated") else 0) + (250 if has_photo else 0) + sum(links[i].values())
        popularity.append(score)
    timelines = {
        name: [(year, resolve(catalog, *target)) for year, *target in sorted(events)]
        for name, events in read("timeline.json").items()
    }
    return rows, photos, series, seasons_by_show, connections, timelines, popularity


def emit():
    rows, photos, series, seasons_by_show, connections, timelines, popularity = build_index()
    lines = ["/* Generated by build_catalog.py. */", "static const char* categories[] = {"]
    lines += [f"\t{c_string(category)}," for category in CATEGORIES]
    lines += ["};", "static const char* shows[] = {"]
    lines += [f"\t{c_string(show['name'])}," for show in series]
    lines += ["};", "static const unsigned char showSeasons[][10] = {"]
    for seasons in seasons_by_show:
        if len(seasons) > 9:
            raise ValueError("Update the maximum season count.")
        lines.append(c_row(len(seasons), *seasons))
    lines += ["};", "static const Article articles[] = {"]
    destinations = []
    ep_images_path = ROOT / "episode-images.json"
    ep_images = json.loads(ep_images_path.read_text(encoding="utf-8")) if ep_images_path.is_file() else {}
    for i, row in enumerate(rows):
        is_episode = "show" in row
        if is_episode:
            fname = ep_images.get(row.get("source"))
            photo = {"image": fname, "caption": "TVmaze"} if fname else {}
        else:
            photo = photos.get((row["category"], row["name"]), {})
        related = connections[i]
        text = "\n\n".join(row["details"]) if row.get("details") else row.get("summary")
        fields = [row["name"], text, photo.get("image"), photo.get("caption"), row.get("aired"), row.get("summary")]
        lines.append(c_row(
            *map(c_string, fields), -1 if is_episode else CATEGORIES.index(row["category"]),
            row.get("show", -1), row.get("season", -1), row.get("episode", -1),
            row.get("year", 0), popularity[i], len(destinations), len(related)
        ))
        destinations.extend(related)
    lines += ["};", "static const Connection relatedArticles[] = {"]
    lines.extend(c_row(target, c_string(label), strength) for target, label, strength in destinations)
    lines += ["};", "static const char* timelineNames[] = {"]
    lines.extend(f"\t{c_string(name)}," for name in timelines)
    lines += ["};", "static const TimedEvent timeline[] = {"]
    for track, events in enumerate(timelines.values()):
        for year, target in events:
            lines.append(c_row(year, target, track))
    featured_ship = resolve(rows, "Enterprise-D", "Ships")
    return "\n".join(lines + ["};", f"static const int featuredShip = {featured_ship};", ""])


if __name__ == "__main__":
    Path(sys.argv[1]).write_text(emit(), encoding="utf-8")
