#!/usr/bin/env python3
"""Download the pinned hardware references used by the register tests."""

from hashlib import sha256
from pathlib import Path
import tempfile
from urllib.request import urlopen


REFS = Path(__file__).resolve().parent / "ref"
RAW = "https://raw.githubusercontent.com"
REVISIONS = {
    "cc65": ("cc65/cc65", "eebf54af545f4ae52f8489a2f6d4d5f93e7942d2"),
    "core": ("MEGA65/mega65-core", "289f1700f868bad49a23ae5e638114fd32180d46"),
    "llvm-mos": ("llvm-mos/llvm-mos-sdk", "555253f65a0fa3b4bbe8a203fe21f160da27f931"),
    "user-guide": ("MEGA65/mega65-user-guide", "e04ae2a75718a2b88432b2e1183f784422f398ed"),
}
CC65_FOLDER = {"mega65.cfg": "cfg", "mega65.inc": "asminc"}


def source_url(name):
    project, filename = name.split("/")
    repo, commit = REVISIONS[project]
    if project == "cc65":
        filename = f"{CC65_FOLDER.get(filename, 'include')}/{filename}"
    elif project == "llvm-mos":
        filename = f"mos-platform/mega65/{filename}"
    return f"{RAW}/{repo}/{commit}/{filename}"


def main():
    for line in (REFS / "SHA256SUMS").read_text().splitlines():
        digest, name = line.split()
        path = REFS / name
        if not path.is_file() or sha256(path.read_bytes()).hexdigest() != digest:
            url = source_url(name)
            with urlopen(url, timeout=30) as response:
                data = response.read()
            if sha256(data).hexdigest() != digest:
                raise SystemExit(f"SHA-256 mismatch for {url}")
            path.parent.mkdir(parents=True, exist_ok=True)
            with tempfile.TemporaryDirectory(dir=path.parent) as directory:
                temp = Path(directory) / path.name
                temp.write_bytes(data)
                temp.replace(path)
        print(f"Verified {name}")


if __name__ == "__main__":
    main()
