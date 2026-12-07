"""Prepare the official 4.0 dependencies without its Python 2 downloader."""

import json
from pathlib import Path
import shutil
import sys
import tempfile
import time
import urllib.request
import zipfile


DEPENDENCY_COMMIT = "14040dbbcc14c12e5783c43003d9e5890c82de26"


def restore_missing(source, destination):
    """Preserve team assets when restoring the omitted official template files."""
    for item in source.rglob("*"):
        target = destination / item.relative_to(source)
        if item.is_file() and not target.exists():
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(item, target)


def main():
    sdk = Path(sys.argv[1]).resolve()
    config = json.loads((sdk / "external/config.json").read_text())
    if config["version"] != "metal-support-22":
        raise RuntimeError("Unexpected SDK dependency version: " + config["version"])
    url = (
        "https://codeload.github.com/cocos2d/cocos2d-x-3rd-party-libs-bin/zip/"
        + DEPENDENCY_COMMIT
    )
    print("Cocos2d-x 4.0 / metal-support-22 / " + DEPENDENCY_COMMIT, flush=True)
    with tempfile.TemporaryDirectory() as temporary:
        temporary = Path(temporary).resolve()
        archive = temporary / "dependencies.zip"
        for attempt in range(3):
            try:
                with urllib.request.urlopen(url, timeout=120) as response:
                    with archive.open("wb") as output:
                        shutil.copyfileobj(response, output)
                break
            except (OSError, TimeoutError):
                if attempt == 2:
                    raise
                time.sleep(5)
        with zipfile.ZipFile(archive) as bundle:
            # Only extract paths contained inside the temporary directory.
            for entry in bundle.infolist():
                if not (temporary / entry.filename).resolve().is_relative_to(temporary):
                    raise RuntimeError("Unsafe dependency archive path")
            bundle.extractall(temporary)
        root = temporary / ("cocos2d-x-3rd-party-libs-bin-" + DEPENDENCY_COMMIT)
        for item in root.iterdir():
            target = sdk / "external" / item.name
            if item.is_dir():
                shutil.copytree(item, target, dirs_exist_ok=True)
            else:
                shutil.copy2(item, target)
        for name, folder in config.get("move_dirs", {}).items():
            source = sdk / "external" / name
            if source.exists():
                destination = sdk / folder / name
                destination.parent.mkdir(parents=True, exist_ok=True)
                shutil.move(str(source), str(destination))
    template = sdk / "templates/cpp-template-default"
    restore_missing(template / "Resources", Path("Resources"))
    restore_missing(template / "proj.win32/res", Path("proj.win32/res"))
    for filename in ("Resources/fonts/Marker Felt.ttf", "proj.win32/res/game.ico"):
        if not Path(filename).is_file():
            raise RuntimeError("Missing template asset: " + filename)
    print("Dependencies and template assets ready.", flush=True)


if __name__ == "__main__":
    main()
