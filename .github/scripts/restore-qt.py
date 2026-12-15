"""Activate a cached desktop Qt SDK, or let the installer replace it."""
import os
from pathlib import Path
import subprocess
import tempfile


def check_sdk(directory, version):
    # The installer chooses the kit name (e.g. macos, gcc_64 or msvc2022_64).
    kits = list((directory / version).glob("*/lib/cmake/Qt6/Qt6Config.cmake"))
    if len(kits) != 1:
        return None
    root = kits[0].parents[3]  # <kit>/lib/cmake/Qt6/Qt6Config.cmake
    for module in ("Qt6Core", "Qt6Widgets", "Qt6NetworkAuth"):
        if not (root / "lib/cmake" / module / f"{module}Config.cmake").is_file():
            return None
    if not any((root / "plugins/imageformats").glob("*qwebp*")):
        return None
    qmake = root / "bin" / ("qmake.exe" if os.environ["RUNNER_OS"] == "Windows" else "qmake")
    try:
        actual = subprocess.check_output([qmake, "-query", "QT_VERSION"], text=True, timeout=15)
    except (OSError, subprocess.SubprocessError):
        return None
    return root if actual.strip() == version else None


def main():
    directory = Path(os.environ["RUNNER_TEMP"]) / "blue-goose-sdk/Qt"
    if not directory.exists():
        return
    root = check_sdk(directory, os.environ["QT_VERSION"])
    if root is None:
        print("::warning::Incomplete or mismatched Qt cache. Reinstalling Qt.")
        directory.rename(Path(tempfile.mkdtemp(dir=directory.parent)) / "Qt")
        return

    # Match install-qt-action's desktop environment on all three hosts.
    extra_paths = {}
    if os.environ["RUNNER_OS"] == "Linux":
        extra_paths["LD_LIBRARY_PATH"] = root / "lib"
    if os.environ["RUNNER_OS"] != "Windows":
        extra_paths["PKG_CONFIG_PATH"] = root / "lib/pkgconfig"
    with open(os.environ["GITHUB_ENV"], "a", encoding="utf-8") as env:
        print(f"QT_ROOT_DIR={root}", file=env)
        print(f"QT_PLUGIN_PATH={root / 'plugins'}", file=env)
        print(f"QML2_IMPORT_PATH={root / 'qml'}", file=env)
        for name, value in extra_paths.items():
            previous = os.environ.get(name)
            prefix = previous + os.pathsep if previous else ""
            print(f"{name}={prefix}{value}", file=env)
    with open(os.environ["GITHUB_PATH"], "a", encoding="utf-8") as path:
        print(root / "bin", file=path)
    with open(os.environ["GITHUB_OUTPUT"], "a", encoding="utf-8") as output:
        print("ready=true", file=output)


if __name__ == "__main__":
    main()
