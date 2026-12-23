"""Maintain the reviewed, data-only Mango Community catalog. No publishing."""
import argparse
import http.client
import json
import os
from pathlib import Path
import re
import tempfile
import unicodedata

ROOT = Path(__file__).resolve().parents[1]
CATALOG = ROOT / "workshop/catalog.txt"
MAX_BYTES, MAX_PACK, MAX_COUNT = 256 * 1024, 128 * 1024, 80
REPO = "Lorkydey/MangoMenu"
VEHICLES = {row.split("|")[1] for row in (ROOT / "resources/vehicles.txt").read_text(
    encoding="utf-8-sig").splitlines() if "|" in row and not row.startswith("#")}
TYPES = {"car", "guns", "look", "scene", "challenge", "theme", "chaos", "form"}


def require(ok, message):
    if not ok:
        raise ValueError(message)


def name(s):
    require(s and s.isprintable() and s[0] not in "#;" and "|" not in s and len(s.encode()) <= 80,
            "invalid name, title or author")


def number(s, lo, hi):
    require(re.fullmatch(r"-?[0-9]{1,10}", s) and lo <= int(s) <= hi, "integer out of range")
    return int(s)


def fields(text, pack=False):
    result = {}
    for raw in text.split("\n"):
        line = raw.strip()
        require(len(raw.encode()) <= 60000 and raw.isprintable(), "invalid line")
        if not line or line.startswith("#") or (pack and line.startswith(";")):
            continue
        key, sep, value = line.partition("=")
        require(sep and re.fullmatch(r"[a-zA-Z0-9._]{1,48}", key)
                and key not in result and len(result) < 4096, "duplicate or invalid key")
        result[key] = value.strip()
    return result


def ids(s, maximum):
    words = s.split(",")
    require(1 <= len(words) <= maximum and len(set(words)) == len(words)
            and all(re.fullmatch("[0-9A-F]{8}", w) and int(w, 16) for w in words),
            "invalid or repeated ID")
    return words


def car(raw):
    parts = raw.split("|")
    require(len(parts) == 8, "invalid car build")
    title, model, key, kit, preset, dirt, slots, extras = parts
    name(title)
    require(model in VEHICLES and re.fullmatch("[0-9A-F]{16}", key) and int(key, 16)
            and all(re.fullmatch("[0-9A-F]{8}", s) for s in (kit, preset))
            and re.fullmatch(r"-?(?:0|[1-9][0-9]{0,2})\.[0-9]{2}", dirt)
            and -1 <= float(dirt) <= 100, "invalid car model or settings")
    for value, cap, pattern in ((slots, 1024, "[1-9A-F][0-9A-F]{0,7}:(?:0|[1-9A-F][0-9A-F]{0,7})"),
                                (extras, 2048, "[1-9A-F][0-9A-F]{0,7}")):
        if value:
            values = value.split(",")
            require(len(values) <= cap and all(re.fullmatch(pattern, x) for x in values),
                    "invalid car parts")


def look(raw):
    model, _, data = raw.partition("|")
    require(len(raw.encode()) <= 16384 and re.fullmatch("[a-zA-Z0-9_]{1,64}", model), "invalid outfit")
    exact = 0
    wearable = False
    for i, piece in enumerate(data.split(",")):
        if piece.startswith("look:") and i == 0:
            number(piece[5:], 0, 2048)
        elif re.fullmatch(r"=[0-9A-F]{8}:[0-9A-F]{8}(?::[0-9A-F]{16}:[0-9A-F]{8}:-?[0-9])?", piece):
            exact += 1
        elif re.fullmatch(r"[-?][0-9A-F]{8}", piece):
            continue
        else:
            require(re.fullmatch("[0-9A-F]{16}:[0-9A-F]{8}", piece), "invalid outfit item")
        wearable = True
    require(wearable and exact <= 128, "invalid outfit size")


def points(values):
    require(all(re.fullmatch(r"-?[0-9]{1,5}(?:\.[0-9]{1,8})?", val) and abs(float(val)) < 20000
                for val in values), "invalid scene coordinates")


def scene(data):
    count = number(data.pop("count", ""), 1, 96)
    parents = [0]
    for i in range(count):
        prefix = f"object.{i}"
        row = data.pop(prefix, "").split()
        require(len(row) == 14 and re.fullmatch("[A-Fa-f0-9]{1,16}", row[0])
                and int(row[0], 16), "invalid object")
        points(row[1:7])
        for flag in row[7:10] + row[12:]:
            number(flag, 0, 1)
        number(row[10], 0, 255)
        parents.append(number(row[11], 0, count))
        for j in range(32):
            path = data.pop(f"{prefix}.path.{j}", None)
            if path is None:
                break
            route = path.split()
            require(len(route) == 3, "invalid route")
            points(route)
    for i in range(1, count + 1):
        seen = set()
        while i:
            require(i not in seen, "cyclic scene attachment")
            seen.add(i)
            i = parents[i]


def validate(entry):
    data = entry.copy()
    require(data.pop("format", "") == "MANGO1", "expected format=MANGO1")
    kind = data.pop("type", "")
    require(kind in TYPES, "unknown pack type")
    for field in ("title", "author"):
        name(data.pop(field, ""))
    require(len(data.pop("description", "").encode()) <= 168, "description too long")
    if "issue" in data:
        require(re.fullmatch(r"[1-9][0-9]{0,8}", data.pop("issue"))
                and re.fullmatch(r"[0-9]{1,8}", data.pop("votes", "0")), "invalid issue or votes")
    if kind == "theme":
        for key in ("accent", "accent2"):
            require(re.fullmatch("[0-9a-fA-F]{8}", data.pop(key, "")), "invalid theme color")
    elif kind == "challenge":
        require(data.pop("event", "") in ("Hot Feet", "Car Roulette", "Last 50 Credits", "Survive Chaos"),
                "unknown challenge")
        seconds = data.pop("duration", "60")
        require(len(seconds) <= 3 and number(seconds, 15, 600) % 15 == 0
                and re.fullmatch("[01]{2}", data.pop("modifiers", "00")), "invalid challenge rules")
    elif kind == "chaos":
        interval = data.pop("interval", "")
        require(len(interval) <= 3 and number(interval, 10, 120) % 5 == 0
                and re.fullmatch("[01]{5}", data.pop("switches", "")), "invalid chaos settings")
    elif kind == "guns":
        guns = ids(data.pop("guns", ""), 6)
        require(data.pop("drawn", "00000000") in guns + ["00000000"], "invalid drawn weapon")
        for gun in guns:
            parts = data.pop("mod." + gun, "-")
            if parts != "-":
                ids(parts, 40)
    elif kind == "car":
        car(data.pop("build", ""))
    elif kind == "look":
        look(data.pop("look", ""))
    elif kind == "form":
        require(re.fullmatch(r"[a-zA-Z0-9_]{1,64}", data.pop("model", "")), "invalid ped model")
    else:
        scene(data)
    require(not data, "unexpected fields: " + ", ".join(data)[:160])


def read(path, limit):
    require(path.is_file() and not path.is_symlink(), "expected a regular local file")
    with path.open("rb") as f:
        blob = f.read(limit + 1)
    require(len(blob) <= limit, "file too large")
    text = blob.decode("utf-8-sig").replace("\r\n", "\n")
    require("\0" not in text and "\r" not in text, "unexpected binary data")
    return text


def parse_catalog(text):
    require(len(text.encode()) <= MAX_BYTES, "catalog exceeds 256 KiB")
    entries, seen = [], set()
    for block in re.split(r"^ *--- *$", text, flags=re.M):
        pack = fields(block)
        if not pack:
            continue
        validate(pack)
        key = tuple(unicodedata.normalize("NFKC", pack[k]).casefold() for k in ("author", "title", "type"))
        require(key not in seen, "duplicate author, title and type")
        seen.add(key)
        entries.append(pack)
    require(len(entries) <= MAX_COUNT, "catalog exceeds 80 entries")
    return entries


def github_votes(issue):
    # A specific host, anonymous HTTPS GET only. Do not follow redirects or
    # consume a token, issue text, links or attachments from the submission.
    conn = http.client.HTTPSConnection("api.github.com", timeout=10)
    try:
        conn.request("GET", f"/repos/{REPO}/issues/{issue}", headers={
            "User-Agent": "MangoCommunityCatalog",
            "Accept": "application/vnd.github+json",
        })
        response = conn.getresponse()
        require(response.status == 200, f"GitHub issue #{issue}, HTTP {response.status}")
        body = response.read(1024 * 1024 + 1)
        require(len(body) <= 1024 * 1024, "GitHub response too large")
        data = json.loads(body)
        require(isinstance(data, dict) and data.get("number") == issue
                and "pull_request" not in data and isinstance(data.get("reactions"), dict),
                f"expected GitHub issue #{issue}")
        count = data["reactions"].get("+1")
        require(type(count) is int and 0 <= count <= 99999999, "invalid reaction count")
        return count
    finally:
        conn.close()


def save(path, text):
    parse_catalog(text)
    temp = None
    try:
        with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as out:
            temp = Path(out.name)
            out.write(text.encode())
            out.flush()
            os.fsync(out.fileno())
        os.replace(temp, path)
    finally:
        if temp is not None and temp.exists():
            temp.unlink()


def add(path, source, issue, author=None):
    require(source.suffix.lower() == ".mango", "expected a reviewed .mango file")
    pack = fields(read(source, MAX_PACK), pack=True)
    require(not {"issue", "votes", "downloads"}.intersection(pack), "remove popularity metadata")
    if author:
        pack["author"] = author.strip()
    require(pack.get("author", "").casefold() != "local", "provide --author for local exports")
    validate(pack)
    pack["issue"] = str(number(str(issue), 1, 999999999))
    old = read(path, MAX_BYTES) if path.exists() else ""
    existing = parse_catalog(old)
    require(not any(int(e.get("issue", 0)) == int(issue) for e in existing),
            "this issue already has a pack")
    new = "\n".join(f"{key}={value}" for key, value in pack.items())
    sep = "\n---\n" if existing else "\n" if old else ""
    save(path, old.rstrip("\n") + sep + new + "\n")


def refresh(path, issue=None):
    text = read(path, MAX_BYTES)
    entries = parse_catalog(text)
    numbers = {int(e["issue"]) for e in entries if "issue" in e}
    if issue is not None:
        require(issue in numbers, "issue absent from catalog")
        numbers = {issue}
    counts = {n: github_votes(n) for n in sorted(numbers)}
    blocks = re.split(r"(^ *--- *$)", text, flags=re.M)
    for i in range(0, len(blocks), 2):
        n = int(fields(blocks[i]).get("issue", 0))
        if n in counts:
            value = "votes=" + str(counts[n])
            block, replaced = re.subn(r"^ *votes=.*$", value, blocks[i], flags=re.M)
            blocks[i] = block if replaced else block.rstrip("\n") + "\n" + value + "\n"
    updated = "".join(blocks)
    if updated != text:
        save(path, updated)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--add", type=Path, help="Local .mango file already reviewed and tested")
    mode.add_argument("--refresh", action="store_true", help="Read public GitHub issue reactions")
    parser.add_argument("--issue", type=int, help="Submission issue number in " + REPO)
    parser.add_argument("--author", help="Credited creator, required for Local exports")
    args = parser.parse_args()
    try:
        if args.refresh:
            require(args.author is None, "--author applies only to --add")
            refresh(CATALOG, args.issue)
        else:
            require(args.issue is not None, "--add requires --issue")
            add(CATALOG, args.add, args.issue, args.author)
    except (ValueError, OSError, http.client.HTTPException) as exc:
        parser.error(str(exc))
    print("Local catalog checked. Review the diff before opening a PR.")


if __name__ == "__main__":
    main()
