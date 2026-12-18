"""Exercise both portable ZIPs from clean directories with Unicode paths."""
import hashlib
import json
import os
import subprocess
import tempfile
from pathlib import Path
from zipfile import ZipFile

qa = Path(__file__).resolve().parent
source = qa.parent
delivery = source.parent / "La-Taqnat-delivery"
compiler = Path(os.environ["LOCALAPPDATA"]) / "Programs/llvm-mingw-20261117-ucrt-x86_64/bin/x86_64-w64-mingw32-clang.exe"
records = []


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def run(args, directory, check=True):
    return subprocess.run(args, cwd=directory, capture_output=True, timeout=100, check=check,
                          creationflags=subprocess.CREATE_NO_WINDOW)


with tempfile.TemporaryDirectory(prefix="اختبار الحزمة ") as tmp:
    work = Path(tmp)
    observer = work / "observer.exe"
    run([compiler, "-O2", "-municode", qa/"bench/observer.c", "-o", observer,
         "-lpsapi", "-luser32", "-lntdll", "-lgdi32"], work)
    for arch in ("x64", "x86"):
        archive = delivery / f"La-Taqnat-Release-{arch}.zip"
        where = work / arch
        with ZipFile(archive) as z:
            assert z.testzip() is None
            assert sorted(n for n in z.namelist() if n.lower().endswith(".exe")) == [
                "La-Taqnat/LaTaqnat.exe", "La-Taqnat/tools/ots-sanitize.exe"]
            z.extractall(where)
        app = where / "La-Taqnat"
        exe, ini = app / "LaTaqnat.exe", app / "azkar.ini"
        assert sha(exe) == sha(source/f"out-{arch}"/"LaTaqnat.exe")
        assert ini.read_bytes() == (source/"azkar.ini").read_bytes()
        initial = sha(ini)
        starts = []
        for rep in (1,2):
            result = run([observer, exe, "candidate", "110", "2", str(rep), "launch"], app)
            metrics = result.stdout.decode("ascii").strip().split(",")
            assert len(metrics)==5 and int(metrics[1])==rep
            starts.append(dict(ready_ms=float(metrics[2]), first_settings_ms=float(metrics[3]),
                               reopen_ms=float(metrics[4]), ini_sha256=sha(ini)))
        assert starts[0]["ini_sha256"] == starts[1]["ini_sha256"]
        ots = app / "tools/ots-sanitize.exe"
        good = run([ots, qa/"import-fixtures/Lateef-Regular.ttf", where/"clean.ttf"], app, check=False)
        assert good.returncode == 0 and (where/"clean.ttf").stat().st_size > 0
        bad = where / "invalid.ttf"
        bad.write_bytes(b"not an OpenType font")
        rejected = run([ots, bad, where/"rejected.ttf"], app, check=False)
        assert rejected.returncode != 0
        records.append(dict(architecture=arch, zip_sha256=sha(archive), exe_sha256=sha(exe),
                            shipped_ini_sha256=initial, starts=starts,
                            ots_valid_exit=good.returncode, ots_invalid_exit=rejected.returncode))
(qa/"addendum-packed-runtime.json").write_text(json.dumps(records, indent=2), encoding="utf-8")
print("PASS: both extracted portable packages launched twice, Settings opened and closed four times per architecture, valid and invalid fonts handled by both shipped helpers.")
