"""Writes the targets of an hour of fuzzing as a JSON list, for .github/workflows/fuzz-hour.yml.

Usage: python .github/scripts/fuzz_request.py <request> <targets>

The request is tests/fuzz/one-hour.txt: one target per line, and comments that start with "#". The targets are the
list that the linux-fuzz build writes (cmake/NexumFuzzing.cmake), with "<target>_fuzz <folder of its seeds>" per line.
A name that is not a target, a repeated name and an empty request are errors: a target left out without a word would
look like one that ran for its hour.
"""
import json
import sys
from pathlib import Path


def main(request: str, targets: str) -> int:
    known = {line.split(" ", 1)[0].removesuffix("_fuzz")
             for line in Path(targets).read_text(encoding="utf-8").splitlines()}
    asked: list[str] = []
    errors: list[str] = []
    for number, line in enumerate(Path(request).read_text(encoding="utf-8").splitlines(), start=1):
        name = line.strip()
        if not name or name.startswith("#"):
            continue
        if name not in known:
            errors.append(f"line {number}: '{name}' is not a fuzz target of the linux-fuzz build")
        elif name in asked:
            errors.append(f"line {number}: '{name}' is asked for twice")
        asked.append(name)
    if not asked:
        errors.append("no target is asked for")
    for error in errors:
        print(f"{request}: {error}", file=sys.stderr)
    if errors:
        print(f"The fuzz targets are: {', '.join(sorted(known))}", file=sys.stderr)
        return 1
    print(json.dumps(asked))
    return 0


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:]))
