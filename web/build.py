#!/usr/bin/env python3
"""Build a self-contained Pages directory from the simulator and a pinned release."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import urllib.request

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / "tools"))
import fm1_install

site = root / "out/site"
if site.exists():
    shutil.rmtree(site)
shutil.copytree(root / "web/site", site)
subprocess.run([os.environ.get("CLANG", "clang"), "--target=wasm32", "-O3",
                "-ffreestanding", "-nostdlib", "-fvisibility=hidden", "-ffp-contract=off",
                "-Ifirmware/gen", "-Wl,--no-entry", "-Wl,--export-dynamic",
                "-Wl,--export-memory", "web/simulator.c", "-o", site / "lattice.wasm"],
               cwd=root, check=True)
release = json.loads((site / "release.json").read_text())
url = "https://github.com/toonvank/fm1-lattice/releases/download/{tag}/{file}".format(**release)
with urllib.request.urlopen(url, timeout=60) as response:
    data = response.read()
if hashlib.sha256(data).hexdigest() != release["sha256"]:
    raise SystemExit("Release package checksum differs")
package = site / release["file"]
package.write_bytes(data)
product, image = fm1_install.load_package(package, force=False)
if product != release["product"] or fm1_install.package_board(image) != "fm1":
    raise SystemExit("Unexpected firmware identity or board")
print("Verified", product, url)
