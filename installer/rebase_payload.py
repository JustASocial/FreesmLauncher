"""Reuse the last release's verified runtime and bootstrap for upstream-only CI rebuilds."""
import hashlib
from pathlib import Path
import shutil
import struct
import sys
import zipfile


def unpack(previous, digest, stage, bootstrap):
    if not digest.startswith("sha256:") or len(digest) != 71:
        raise ValueError("Missing GitHub asset digest")
    with previous.open("rb") as f:
        checksum = hashlib.sha256()
        for block in iter(lambda: f.read(1024 * 1024), b""):
            checksum.update(block)
        if checksum.hexdigest() != digest[7:]:
            raise ValueError("Unexpected installer hash")
        f.seek(-48, 2)
        length, expected, magic = struct.unpack("<Q32s8s", f.read(48))
        size = f.tell() - 48 - length
        if magic != b"FHZSET01" or size < 1:
            raise ValueError("Unknown bootstrap format")
        f.seek(0)
        bootstrap.write_bytes(f.read(size))
        stream = hashlib.sha256()
        while length:
            block = f.read(min(length, 1024 * 1024))
            if not block:
                raise ValueError("Truncated payload")
            stream.update(block)
            length -= len(block)
        if stream.digest() != expected:
            raise ValueError("Unexpected payload hash")
    with zipfile.ZipFile(previous) as archive:
        for entry in archive.infolist():
            path = Path(entry.filename).relative_to("HorizonPreview")
            if ".." in path.parts or ":" in str(path) or path.is_absolute():
                raise ValueError("Invalid path")
            if path.parts[0] not in {"UserData", "runtime", "fonts", "Freesm-LICENSE.txt"}:
                continue
            target = stage / path
            target.parent.mkdir(parents=True, exist_ok=True)
            with archive.open(entry) as src, target.open("wb") as dst:
                shutil.copyfileobj(src, dst)


if __name__ == "__main__":
    unpack(Path(sys.argv[1]), sys.argv[2], Path(sys.argv[3]), Path(sys.argv[4]))
