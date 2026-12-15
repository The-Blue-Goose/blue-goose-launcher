"""Keep a rolling set of vcpkg binary archives for one Actions platform."""
import os
from pathlib import Path
import sys


def main():
    root = Path(os.environ["RUNNER_TEMP"]) / "vcpkg-archives"
    root.mkdir(parents=True, exist_ok=True)
    archives = {path.stem: path for path in root.glob("*/*.zip")}
    snapshot = root.parent / "vcpkg-before.txt"

    if sys.argv[1] == "prepare":
        snapshot.write_text("\n".join(sorted(archives)))
        with open(os.environ["GITHUB_ENV"], "a", encoding="utf-8") as env:
            print(f"VCPKG_BINARY_SOURCES=clear;files,{root},readwrite", file=env)
        return

    # vcpkg decides compatibility, even if GitHub successfully restored the cache.
    # Only publish archives used by this build, never the build tree or credentials.
    status = Path("build/vcpkg_installed/vcpkg/status")
    if not status.is_file():
        print("No vcpkg status file. Skipping cache refresh.")
        return
    installed = {line[5:] for line in status.read_text(encoding="utf-8").splitlines() if line.startswith("Abi: ")}
    before = set(snapshot.read_text().splitlines())
    current = installed.intersection(archives)
    stats = f"vcpkg archives: {len(before & current)} reusable, {len(current - before)} new, {len(installed)} required"
    print(stats)
    if summary := os.environ.get("GITHUB_STEP_SUMMARY"):
        with open(summary, "a", encoding="utf-8") as report:
            print(f"**{os.environ['RUNNER_OS']} ({os.environ['RUNNER_ARCH']})** · {stats}", file=report)
    if not current or current == before:
        return
    for key in archives.keys() - current:
        archives[key].unlink()
    with open(os.environ["GITHUB_OUTPUT"], "a", encoding="utf-8") as output:
        print("refresh=true", file=output)


if __name__ == "__main__":
    main()
