"""Structural preflight only; does not prove compatibility or safety."""
import argparse
import json
from pathlib import PurePosixPath
from zipfile import ZipFile

def check(path):
    with ZipFile(path) as z:
        names = [n for n in z.namelist() if not n.endswith("/")]
        if any(PurePosixPath(n).is_absolute() or ".." in PurePosixPath(n).parts or "\\" in n for n in names):
            raise ValueError("Unsafe archive path")
        targets = {"Windows": ".dll", "WindowsServer": ".dll", "LinuxServer": ".so"}
        for target, extension in targets.items():
            entries = [n for n in names if n.startswith(target + "/")]
            manifests = [n for n in entries if PurePosixPath(n).name == "FactoryCrisis.uplugin"]
            if len(manifests) != 1:
                raise ValueError(f"{target}: expected one FactoryCrisis.uplugin")
            descriptor = json.loads(z.read(manifests[0]))
            if descriptor.get("SemVersion") != descriptor.get("VersionName"):
                raise ValueError(f"{target}: mismatched versions")
            if not any(p.get("Name") == "SML" and p.get("Enabled") and p.get("SemVersion") for p in descriptor.get("Plugins", [])):
                raise ValueError(f"{target}: missing SML dependency")
            if not any("FactoryCrisis" in PurePosixPath(n).name and n.endswith(extension) for n in entries):
                raise ValueError(f"{target}: missing compiled module")
        print("Structural preflight passed; test in game before publication.")

if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("archive")
    check(parser.parse_args().archive)
