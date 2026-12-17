"""Print a compact map of tracked engine and game files."""

import argparse
import os
import subprocess
from collections import defaultdict
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("fragment", nargs="?", default="", help="case-insensitive path fragment")
    parser.add_argument("--limit", "-Limit", type=int, default=20, help="maximum folders (default 20)")
    args = parser.parse_args()
    if not 1 <= args.limit <= 1000:
        parser.error("--limit must be between 1 and 1000")

    root = Path(__file__).resolve().parents[1]
    try:
        files = subprocess.check_output(["git", "ls-files", "-z", "--", "engine", "games"], cwd=str(root))
    except (OSError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"Cannot list tracked files: {error}\n")

    fragment = args.fragment.replace("\\", "/").casefold()
    folders = defaultdict(list)
    for path in os.fsdecode(files).split("\0"):
        if path and fragment in path.casefold():
            folder, name = path.rsplit("/", 1)
            folders[folder].append(name)

    if not folders:
        print("No matching tracked files in engine/ or games/.")
    for folder in sorted(folders)[:args.limit]:
        names = folders[folder]
        more = f" (+{len(names) - 8} files)" if len(names) > 8 else ""
        print(f"{folder}/ {' '.join(names[:8])}{more}")
    if len(folders) > args.limit:
        print(f"+{len(folders) - args.limit} folders. Narrow the filter or increase --limit.")


if __name__ == "__main__":
    main()
