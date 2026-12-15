"""Check the static preview and optionally regenerate its art-only sample ZIP."""
import argparse
import json
import re
from pathlib import Path
from zipfile import ZipFile, ZipInfo

dist = Path(__file__).resolve().parent / "dist"
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--rebuild-sample", action="store_true")
args = parser.parse_args()


def check(condition, message):
    if not condition:
        raise SystemExit(message)


page = (dist / "index.html").read_text(encoding="utf-8")
release = json.loads((dist / "launcher.json").read_bytes())
check(release["releaseUrl"] in page, "Release URL missing from page")
check(release["releaseUrl"].endswith("/tag/v" + release["version"]), "Release tag mismatch")
check(release["version"].split("-")[0] in page, "Preview label missing")
for platform in release["platforms"].values():
    base = release["releaseUrl"].replace("/tag/", "/download/")
    check(platform["url"].startswith(base + "/"), "Asset tag mismatch")

sample = "blue-goose.example.json"
catalog = json.loads((dist / sample).read_bytes())
check(catalog["schema"] == 1 and len(catalog["packs"]) == 4, "Expected four schema 1 packs")
files = {sample: (dist / sample).read_bytes()}
for pack in catalog["packs"]:
    check(pack["source"] is None, "Only placeholders belong in the sample")
    check(re.fullmatch(r"[a-z0-9-]+", pack["id"]), "Invalid sample ID")
    for field, suffix in (("background", ""), ("logo", "-logo")):
        path = f"assets/{pack['id']}{suffix}.webp"
        check(pack[field] == path and path not in files, f"Wrong or duplicate asset {path}")
        check(f'src="{path}"' in page, f"Missing from gallery: {path}")
        files[path] = (dist / path).read_bytes()

archive = dist / "blue-goose-sample.zip"
if args.rebuild_sample:
    with ZipFile(archive, "w") as bundle:
        for name, data in files.items():
            bundle.writestr(ZipInfo(name), data)
with ZipFile(archive) as bundle:
    check(sorted(bundle.namelist()) == sorted(files), "Unexpected ZIP contents")
    for name, data in files.items():
        check(bundle.read(name) == data, f"Stale sample ZIP entry: {name}")

for link in re.findall(r'(?:href|src)="([^"]+)"', page):
    if link.startswith("#"):
        check(f'id="{link[1:]}"' in page, f"Unmatched anchor {link}")
    elif not link.startswith("https://"):
        check((dist / link).is_file(), f"Missing {link}")
print("Preview metadata, local links, four packs and all nine ZIP entries verified.")
