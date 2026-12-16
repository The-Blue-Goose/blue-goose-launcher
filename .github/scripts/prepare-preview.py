#!/usr/bin/env python3
"""Collect the four release files from this run and verify them before publishing."""
import hashlib
import json
import os
from pathlib import Path
import plistlib
import shutil
import subprocess
from zipfile import ZipFile


def collect(item, output):
    archive = output.parent / f"{item['id']}.zip"
    endpoint = f"repos/{os.environ['GITHUB_REPOSITORY']}/actions/artifacts/{item['id']}/zip"
    with archive.open("wb") as stream:
        subprocess.run(["gh", "api", endpoint], stdout=stream, check=True)
    with archive.open("rb") as stream:
        if item["digest"] != "sha256:" + hashlib.file_digest(stream, "sha256").hexdigest():
            raise SystemExit(f"Artifact digest mismatch for {output.name}")
    with ZipFile(archive) as bundle:
        files = [entry for entry in bundle.infolist() if not entry.is_dir()]
        if len(files) != 1 or not files[0].filename.endswith(output.suffix) or not files[0].file_size:
            raise SystemExit(f"Unexpected contents for {output.name}")
        with bundle.open(files[0]) as src, output.open("xb") as dest:
            shutil.copyfileobj(src, dest)
    archive.unlink()
    print(f"Verified {output.name}")


def main():
    repo = os.environ["GITHUB_REPOSITORY"]
    run = os.environ["GITHUB_RUN_ID"]
    sha = os.environ["GITHUB_SHA"]
    temp = Path(os.environ["RUNNER_TEMP"])
    out = temp / "preview-assets"
    out.mkdir()
    endpoint = f"repos/{repo}/actions/runs/{run}/artifacts"
    artifacts = json.loads(subprocess.check_output(["gh", "api", endpoint]))["artifacts"]
    packages = {
        "macOS-{}-Release": "macOS-universal.zip",
        "macOS-{}-Release.dmg": "macOS-universal.dmg",
        "Windows-MSVC-Setup-{}-Release": "Windows-x64-Setup.exe",
        "Linux-{}-Release-x86_64.AppImage": "Linux-x86_64.AppImage",
    }
    for pattern, suffix in packages.items():
        names = {"BlueGooseLauncher-" + pattern.format(sha[:n]) for n in range(7, len(sha) + 1)}
        matches = [a for a in artifacts if a["name"] in names and not a["expired"]]
        if len(matches) != 1:
            raise SystemExit(f"Expected one current artifact for {suffix}")
        collect(matches[0], out / ("BlueGooseLauncher-" + suffix))

    app = temp / "Blue Goose Launcher.app"
    subprocess.run(["ditto", "-xk", out / "BlueGooseLauncher-macOS-universal.zip", temp], check=True)
    with (app / "Contents/Info.plist").open("rb") as stream:
        info = plistlib.load(stream)
    private = {"true": True, "false": False}[os.environ["REPOSITORY_PRIVATE"]]
    if (info.get("BlueGoosePrivateUpdates") is not private
            or info["CFBundleVersion"] != os.environ["VERSION"]
            or info["SUPublicEDKey"] != os.environ["SPARKLE_PUBLIC_KEY"]
            or info["SUFeedURL"] != f"https://raw.githubusercontent.com/{repo}/refs/heads/main/updates/macos.xml"):
        raise SystemExit("Unexpected Mac version or updater configuration")
    binary = app / "Contents/MacOS" / info["CFBundleExecutable"]
    if set(subprocess.check_output(["lipo", "-archs", binary], text=True).split()) != {"arm64", "x86_64"}:
        raise SystemExit("Expected a universal Mac executable")
    subprocess.run(["hdiutil", "verify", out / "BlueGooseLauncher-macOS-universal.dmg"], check=True)
    for suffix, magic in [("Windows-x64-Setup.exe", b"MZ"), ("Linux-x86_64.AppImage", b"\x7fELF")]:
        with (out / ("BlueGooseLauncher-" + suffix)).open("rb") as stream:
            if stream.read(len(magic)) != magic:
                raise SystemExit(f"Unexpected executable format for {suffix}")


if __name__ == "__main__":
    main()
