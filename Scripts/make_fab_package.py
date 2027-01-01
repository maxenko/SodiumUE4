#!/usr/bin/env python3
"""Makes a zip of the plugin that follows Fab's rules for code plugins (https://www.fab.com/technical-requirements).

Run it on a release branch, because Fab wants a separate upload for every engine version:

    git checkout 5.9
    git submodule update --init
    python Scripts/make_fab_package.py --output <folder> --fab-id <ID at the end of the listing's URL>

Fab only allows letters, digits and underscores in file names, wants the publisher's name and the year in every source
file, and accepts nothing that is unused. That does not fit an untouched libsodium submodule, so this script changes a
copy: it leaves out what the plugin does not compile, renames files and adds notices.
"""
import argparse
import datetime
import json
import re
import shutil
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PLUGIN = "SodiumUE4"
MAX_PATH = 170
SOURCE_SUFFIXES = {".c", ".h", ".cpp", ".cs"}
INCLUDE = re.compile(r'^(\s*#\s*include\s*")([^"]+)(")', re.MULTILINE)


def read(path):
    return path.read_text(encoding="utf-8-sig")


def write(path, text):
    path.parent.mkdir(parents=True, exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as handle:
        handle.write(text)


def fab_name(name):
    return name.replace("-", "_")


def copy_sources(source, target, notice):
    """Copies source files with names that Fab allows, adapts their includes and adds a notice where it is missing."""
    for path in sorted(source.rglob("*")):
        if path.suffix not in SOURCE_SUFFIXES:
            continue
        relative = path.relative_to(source)
        destination = target.joinpath(*(fab_name(part) for part in relative.parts))
        if destination.exists():
            sys.exit(f"Two files would be named {destination}")
        text = INCLUDE.sub(lambda match: match[1] + fab_name(match[2]) + match[3], read(path))
        write(destination, notice(text))


def make_descriptor(engine_version, descriptor, fab_id):
    platforms_key = "PlatformAllowList" if int(engine_version.split(".")[0]) >= 5 else "WhitelistPlatforms"
    modules = [module for module in descriptor.pop("Modules") if module["Type"] == "Runtime"]
    for module in modules:
        # Only list platforms that the plugin has been tested on. Buyers rely on it.
        module[platforms_key] = ["Win64"]
    descriptor.pop("MarketplaceURL", None)
    if fab_id:
        descriptor["FabURL"] = f"com.epicgames.launcher://ue/Fab/product/{fab_id}"
    descriptor["Modules"] = modules
    return descriptor


def find_problems(package, publisher, year):
    problems = []
    for path in sorted(package.rglob("*")):
        relative = path.relative_to(package.parent).as_posix()
        if len(relative) > MAX_PATH:
            problems.append(f"Path longer than {MAX_PATH} characters: {relative}")
        # Dots separate extensions, as in SodiumUE4.Build.cs.
        if not re.fullmatch(r"[A-Za-z0-9_]+(\.[A-Za-z0-9_]+)*", path.name):
            problems.append(f"Name with other characters than letters, digits and underscores: {relative}")
        if path.is_dir():
            if not any(path.iterdir()):
                problems.append(f"Empty folder: {relative}")
            continue
        if path.suffix in SOURCE_SUFFIXES:
            head = "\n".join(read(path).splitlines()[:5])
            if publisher not in head or str(year) not in head:
                problems.append(f"No notice with the publisher and the year: {relative}")
            for included in INCLUDE.findall(read(path)):
                if "-" in included[1]:
                    problems.append(f"Include of a renamed file: {relative}: {included[1]}")
    return problems


def main():
    parser = argparse.ArgumentParser(description="Makes a zip of the plugin for Fab.")
    parser.add_argument("--output", type=Path, required=True, help="folder for the package, outside the repository")
    parser.add_argument("--fab-id", help="ID at the end of the listing's URL in the publisher portal")
    parser.add_argument("--publisher", default="Max Enko", help="name as it appears on Fab")
    parser.add_argument("--year", type=int, default=datetime.date.today().year, help="year of publishing")
    args = parser.parse_args()

    descriptor = json.loads(read(ROOT / f"{PLUGIN}.uplugin"))
    engine_version = descriptor.get("EngineVersion")
    if not engine_version:
        sys.exit("The .uplugin file has no EngineVersion. Check out a release branch such as 5.9 first.")
    libsodium = ROOT / "Source" / "ThirdParty" / "libsodium"
    if not (libsodium / "LICENSE").exists():
        sys.exit("libsodium is missing. Run: git submodule update --init")
    output = args.output.resolve()
    if output == ROOT or ROOT in output.parents:
        sys.exit("The output folder must be outside the repository.")

    short_version = ".".join(engine_version.split(".")[:2])
    package = output / f"UE{short_version}" / PLUGIN
    if package.exists():
        shutil.rmtree(package)

    own = f"// Copyright (c) {args.year} {args.publisher}. Licensed under the MIT License.\n"
    third_party = ("// Part of libsodium (https://libsodium.org), Copyright (c) 2013-2026 Frank Denis and contributors.\n"
                   "// ISC License, see Source/ThirdParty/libsodium/LICENSE. Notices further below still apply.\n"
                   f"// Repackaged for {PLUGIN} by {args.publisher}, {args.year}.\n\n")

    def add_own_notice(text):
        text = re.sub(r"^// Copyright \(c\) \d{4} .*\n", "", text)
        return own + text

    for module in ("SodiumUE4", "SodiumUE4Lib"):
        copy_sources(ROOT / "Source" / module, package / "Source" / module, add_own_notice)
    target = package / "Source" / "ThirdParty"
    copy_sources(libsodium / "src" / "libsodium", target / "libsodium" / "src" / "libsodium", lambda text: third_party + text)
    copy_sources(ROOT / "Source" / "ThirdParty" / "libsodium_generated", target / "libsodium_generated", lambda text: third_party + text)
    shutil.copy(libsodium / "LICENSE", target / "libsodium" / "LICENSE")

    (package / "Resources").mkdir(parents=True)
    shutil.copy(ROOT / "Resources" / "Icon128.png", package / "Resources")
    (package / "Docs").mkdir()
    shutil.copy(ROOT / "LICENSE", package / "Docs" / "License.txt")
    write(package / "Config" / "FilterPlugin.ini", "[FilterPlugin]\n/Docs/...\n")
    write(package / f"{PLUGIN}.uplugin", json.dumps(make_descriptor(engine_version, descriptor, args.fab_id), indent="\t") + "\n")

    problems = find_problems(package, args.publisher, args.year)
    if problems:
        sys.exit("The package breaks Fab's rules:\n" + "\n".join(problems))

    archive = output / f"{PLUGIN}_{descriptor['VersionName'].replace('.', '_')}_UE{short_version.replace('.', '_')}_Fab.zip"
    with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as handle:
        for path in sorted(package.rglob("*")):
            if path.is_file():
                handle.write(path, path.relative_to(package.parent).as_posix())
    print(f"Wrote {archive}")
    if not args.fab_id:
        print("FabURL is missing. Create the listing, then run this again with --fab-id before you submit it.")


if __name__ == "__main__":
    main()
