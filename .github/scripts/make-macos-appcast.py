#!/usr/bin/env python3
"""Generate a signed Sparkle feed for a published private GitHub release."""

import argparse
import hashlib
import json
import plistlib
import re
import subprocess
import tempfile
from pathlib import Path
from xml.etree import ElementTree as ET
from zipfile import ZipFile


SPARKLE = "http://www.andymatuschak.org/xml-namespaces/sparkle"
ASSET_NAME = "BlueGooseLauncher-macOS-universal.zip"


def version_parts(version):
    if not re.fullmatch(r"\d+\.\d+\.\d+", version):
        raise SystemExit(f"Expected a three-part macOS version, got {version!r}")
    return tuple(map(int, version.split(".")))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("tag")
    parser.add_argument("archive", type=Path)
    parser.add_argument("--repo", required=True)
    parser.add_argument("--sign-tool", type=Path, required=True)
    parser.add_argument("--key-account", default="blue-goose-launcher")
    parser.add_argument("--output", type=Path, default=Path("updates/macos.xml"))
    args = parser.parse_args()

    release = json.loads(subprocess.check_output([
        "gh", "api", f"repos/{args.repo}/releases/tags/{args.tag}",
    ]))
    if release["draft"] or not release["published_at"]:
        raise SystemExit("Publish the GitHub release before updating the appcast")
    asset = next((item for item in release["assets"] if item["name"] == ASSET_NAME), None)
    if asset is None or asset["state"] != "uploaded":
        raise SystemExit(f"The published release has no {ASSET_NAME}")
    with args.archive.open("rb") as archive:
        digest = hashlib.file_digest(archive, "sha256").hexdigest()
    if asset["digest"] != f"sha256:{digest}" or asset["size"] != args.archive.stat().st_size:
        raise SystemExit("The local archive differs from the GitHub release asset")

    with ZipFile(args.archive) as archive:
        metadata = plistlib.loads(archive.read("Blue Goose Launcher.app/Contents/Info.plist"))
    version = metadata["CFBundleVersion"]
    expected_feed = f"https://raw.githubusercontent.com/{args.repo}/refs/heads/main/updates/macos.xml"
    if args.tag != f"v{version}-preview" or metadata.get("SUFeedURL") != expected_feed:
        raise SystemExit("The bundle must have a matching preview version and a configured updater")
    new_version = version_parts(version)
    version_path = "./channel/item/" + f"{{{SPARKLE}}}version"
    if args.output.exists():
        previous = ET.parse(args.output).findtext(version_path)
        if previous and new_version < version_parts(previous):
            raise SystemExit(f"The feed already has a newer version ({previous})")

    sparkles_tools = args.sign_tool.resolve().parent
    public_key = subprocess.check_output([
        str(sparkles_tools / "generate_keys"), "--account", args.key_account, "-p",
    ], text=True).strip()
    if metadata.get("SUPublicEDKey") != public_key:
        raise SystemExit("The bundle's public key does not match the signing key in the Keychain")

    sign_tool = [str(args.sign_tool.resolve()), "--account", args.key_account]
    signature = subprocess.check_output([*sign_tool, "-p", str(args.archive)], text=True).strip()
    subprocess.run([*sign_tool, "--verify", str(args.archive), signature], check=True)

    ET.register_namespace("sparkle", SPARKLE)
    root = ET.Element("rss", {"version": "2.0"})
    channel = ET.SubElement(root, "channel")
    ET.SubElement(channel, "title").text = "Blue Goose Launcher previews"
    ET.SubElement(channel, "link").text = f"https://github.com/{args.repo}/releases"
    ET.SubElement(channel, "description").text = "Private macOS development previews"
    ET.SubElement(channel, f"{{{SPARKLE}}}bundleIdentifier").text = metadata["CFBundleIdentifier"]
    item = ET.SubElement(channel, "item")
    ET.SubElement(item, "title").text = release["name"]
    ET.SubElement(item, f"{{{SPARKLE}}}version").text = version
    ET.SubElement(item, f"{{{SPARKLE}}}shortVersionString").text = metadata["CFBundleShortVersionString"]
    if minimum_os := metadata.get("LSMinimumSystemVersion"):
        ET.SubElement(item, f"{{{SPARKLE}}}minimumSystemVersion").text = minimum_os
    ET.SubElement(item, "enclosure", {
        "url": f"https://api.github.com/repos/{args.repo}/releases/assets/{asset['id']}",
        "length": str(asset["size"]),
        "type": "application/octet-stream",
        f"{{{SPARKLE}}}edSignature": signature,
    })

    args.output.parent.mkdir(exist_ok=True, parents=True)
    with tempfile.TemporaryDirectory(dir=args.output.parent) as temp:
        feed = Path(temp) / "macos.xml"
        ET.indent(root)
        ET.ElementTree(root).write(feed, encoding="utf-8", xml_declaration=True)
        subprocess.run([*sign_tool, str(feed)], check=True)
        subprocess.run([*sign_tool, "--verify", str(feed)], check=True)
        feed.replace(args.output)


if __name__ == "__main__":
    main()
