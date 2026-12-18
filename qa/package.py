from pathlib import Path
from hashlib import sha256
from zipfile import ZipFile, ZIP_DEFLATED, ZIP_STORED
import json
import struct
import argparse

parser = argparse.ArgumentParser()
parser.add_argument("--source-only", action="store_true", help="Leave the tested release archives unchanged.")
parser.add_argument("--runtime-only", action="store_true", help="Create the two verified portable runtime archives.")
options = parser.parse_args()

source = Path(__file__).resolve().parents[1]
delivery = source.parent / "La-Taqnat-delivery"
delivery.mkdir(exist_ok=True)
records = json.loads((source / "qa/clean-builds-addendum.json").read_text(encoding="utf-8-sig"))

def package(name, entries):
    destination = delivery / name
    temp = destination.with_suffix(".tmp")
    with ZipFile(temp, "w", ZIP_DEFLATED, compresslevel=9) as archive:
        for path, member in sorted(entries):
            archive.write(path, "La-Taqnat/" + member.as_posix(), compress_type=ZIP_STORED if member.parts[0]=="artwork" else ZIP_DEFLATED)
    with ZipFile(temp) as archive:
        assert archive.testzip() is None
        for path, member in entries:
            assert archive.read("La-Taqnat/" + member.as_posix()) == path.read_bytes()
    temp.replace(destination)
    print(name, sha256(destination.read_bytes()).hexdigest())

for arch in (() if options.source_only else ("x86", "x64")):
    folder = source / ("out-" + arch)
    digest = sha256((folder / "LaTaqnat.exe").read_bytes()).hexdigest()
    hashes = [r["sha256"].lower() for r in records if r["architecture"] == arch]
    if hashes != [digest, digest]:
        raise SystemExit(f"Missing matching clean builds for {arch}")
    for binary in (folder / "LaTaqnat.exe", folder / "tools/ots-sanitize.exe"):
        content = binary.read_bytes()
        pe = struct.unpack_from("<I", content, 0x3c)[0]
        signature, machine = struct.unpack_from("<4sH", content, pe)
        if signature != b"PE\x00\x00" or machine != {"x86": 0x14c, "x64": 0x8664}[arch]:
            raise SystemExit(f"Unexpected target machine for {binary}")
    members = [Path("azkar.ini"), Path("LaTaqnat.exe")]
    for name in ("fonts", "notices", "artwork"):
        members.extend(p.relative_to(source) for p in (source / name).iterdir() if p.is_file())
    members.extend(Path("tools", p.name) for p in (source / "vendor/ots" / arch).iterdir()
                   if p.is_file() and p.name != "target.ini")
    inventory = json.loads((source / "qa/artwork-inventory.json").read_text(encoding="utf-8"))
    assert len(inventory)==52 and len({r["id"] for r in inventory})==52
    assert {r["filename"] for r in inventory}=={p.name for p in members if p.parts[0]=="artwork"}
    for r in inventory:
        assert sha256((folder/"artwork"/r["filename"]).read_bytes()).hexdigest()==r["id"]
    entries = [(folder / p, p) for p in members]
    if (folder / "azkar.ini").read_bytes() != (source / "azkar.ini").read_bytes():
        raise SystemExit("Sample INI mismatch")
    entries += [(source / name, Path(name)) for name in ("README.md","BACKUP-SCHEMA.md","CHANGELOG.md")]
    package(f"La-Taqnat-Release-{arch}.zip", entries)

if not options.runtime_only:
    entries = [(p, p.relative_to(source)) for p in source.rglob("*")
               if p.is_file() and p.relative_to(source).parts[0] not in {"out", "out-x86", "out-x64", ".git"}
               and "before-results" not in p.parts and "measurements-r1" not in p.parts and "__pycache__" not in p.parts
               and p.suffix not in {".log", ".bmp"} and p.name not in {"trace.txt","testsprite-standard-prd.json","testsprite-code-summary.yaml"}
               and not p.name.startswith("addendum-defender-")]
    package("La-Taqnat-Release-source-and-QA.zip", entries)
