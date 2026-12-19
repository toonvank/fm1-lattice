#!/usr/bin/env python3
"""Exercise the actual .fwsc on fm1-live; no physical unit required."""
import json
import os
import subprocess
import sys
import tempfile
from array import array
from pathlib import Path
from PIL import Image

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / "tools"))
import fm1_install

exe = os.getenv("FM1_LIVE", "fm1-live")
if "/" in exe:
    exe = str(Path(exe).resolve())
fw = root / "out/lattice.fwsc"
product, image = fm1_install.load_package(fw, force=False)
assert product == "FM-1_5288423" and fm1_install.package_board(image) == "fm1"
out = root / "out/emu"
out.mkdir(exist_ok=True)


def run(folder, args, **env):
    return subprocess.run([exe, "--fwsc", fw, *args], cwd=folder,
                          env=dict(os.environ, FM1_STRICT="1", **env),
                          check=True, timeout=180, text=True, stdout=subprocess.PIPE).stdout


def usb(folder, rescue):
    keys = "0:OCTDN,1100:OCTDN^" if rescue else "1500:e6:4,1890:SAVE,2100:SAVE^"
    args = ["--usb", "--shot", "1800" if rescue else "3600"]
    if not rescue:
        args += ["--flash", "unit.bin"]
    log = run(folder, args, FM1_BENCH_KEYS=keys, FM1_USB_SEND=f"1400:{fm1_install.HS_QUERY.hex()}",
              FM1_USB_WAV="usb.raw", FM1_USB_RATE="44100")
    replies = [bytes.fromhex(line.split("usb in:")[1]) for line in log.splitlines() if "usb in:" in line]
    assert fm1_install.parse_identity(replies[0]).text == ("FM-1_000" if rescue else product)
    if not rescue:
        pcm = array("h", (folder / "usb.raw").read_bytes())
        assert len(pcm) > 2 * 44100
        assert all(max(map(abs, pcm[ch::2])) > 500 for ch in range(2))
        assert (folder / "unit.bin").read_bytes()[0x95000:0x95004] == b"HRBS"
    print("PASS", "OCT- USB rescue" if rescue else "USB identity, stereo capture and flash write")


def bench(folder, reload):
    keys = "" if reload else (
        "1400:C4@95,1550:E4@94,1700:G4@80,2100:C4^,2350:E4^,2450:G4^,"
        "2600:FX,3020:FX^,3200:SEQ,3380:SEQ^,3600:e6:2,3800:EDIT,4000:EDIT^,"
        "4250:REC,4400:REC^,4590:SEQ,4800:SEQ^,5200:LFO,5400:LFO^,6500:LFO,6700:LFO^")
    args = ["--bench", "3200" if reload else "15600"]
    if reload:
        args += ["--flash", "unit.bin"]
    run(folder, args, FM1_BENCH_KEYS=keys, FM1_BENCH_PANEL="panel.ppm",
        FM1_BENCH_WAV="audio.raw", FM1_BENCH_JSON="stats.json")
    stats = json.loads((folder / "stats.json").read_text())
    assert stats["starvedHalves"] == 0 and stats["audioFrames"] > (90000 if reload else 600000), stats
    pcm = array("h", (folder / "audio.raw").read_bytes())
    assert 500 < max(map(abs, pcm)) < 32767 and pcm[::2] != pcm[1::2]
    name = "reloaded" if reload else "matrix"
    with Image.open(folder / "panel.ppm") as im:
        im.save(out / (name + ".png"))
    if reload:
        # MAINFRAME at E1 vs the factory F1. Measure sub cycles after the attack.
        mono = pcm[::2]
        low = [sum(mono[i:i+500]) for i in range(4410, 4410+88200, 25)]
        crossings = sum(a < 0 <= b for a,b in zip(low, low[1:]))
        assert 81 <= crossings <= 85, crossings
    print("PASS", name, stats["audioFrames"], "frames, zero missed buffers")


with tempfile.TemporaryDirectory(dir=out) as tmp:
    folder = Path(tmp)
    (folder / "work").mkdir()
    bench(folder, False)
    usb(folder, True)
    usb(folder, False)
    bench(folder, True)
