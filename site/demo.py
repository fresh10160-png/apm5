#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""The front page's twelve patterns, each from Scene 1 to Scene 2, by the firmware's own code (after app/tests/build.sh):
  site/demo.py OUT.mp3      also writes site/demo.json: number, name, BPM, start, length, the bar that stays in Scene 1, cutoff and resonance in both Scenes"""
import contextlib, io, json, subprocess, sys
from pathlib import Path
import numpy as np
HERE = Path(__file__).resolve().parent; sys.path.insert(0, str(HERE.parent / "app/tools"))
with contextlib.redirect_stdout(io.StringIO()): import make_patterns as M
N = [n for n, _ in M.PATS]; out = []; js = []; fs = 44100; t0 = 0
for n in ("BACKROOM 1", "OPEN ROAD", "RAIN CITY", "LIQUID", "SLOW JAM", "MOTOR TOWN", "END TITLES", "NIGHT BUS", "WEST GLIDE", "HORIZON", "BRASS HALL", "DUSTY 88"):
    b = bytes(M.PATS[N.index(n)][1]); bpm = int.from_bytes(b[20:22], "little") / 10; bar = 240 / bpm; bars = 4 if bar < 2.2 else 3; Path("/tmp/p.bin").write_bytes(b)
    s = f"init pat /tmp/p.bin play run {int(bar * 1000)} " + "".join(f"scene {min(127, k * 5)} run {int((bars - 1) * bar * 1000 / 27)} " for k in range(27)) + "stop run 700\n"
    x = np.frombuffer(subprocess.run(["/tmp/render"], input=s.encode(), capture_output=True, check=True).stdout, np.float32).reshape(-1, 2).copy(); k = int(.45 * fs); x[-k:] *= np.linspace(1, 0, k)[:, None] ** 2
    sc = lambda i, k, lo: round((b[M.O["sc"] + 24 * i + M.SC[k]] - lo) / (127 - lo), 3)      # as the panel's knobs show them, 0 to 1
    js.append([f"P.{N.index(n) + 1:03d}", n, round(bpm), round(t0, 3), round(len(x) / fs, 3), round(bar, 3), sc(0, "CUT", 0), sc(1, "CUT", 0), sc(0, "RES", 13), sc(1, "RES", 13)]); t0 += len(x) / fs; out.append(x)
y = np.concatenate(out); y *= .95 / np.abs(y).max()
subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "f32le", "-ar", str(fs), "-ac", "2", "-i", "-", "-b:a", "192k", sys.argv[1]], input=y.astype("<f4").tobytes(), check=True)
(HERE / "demo.json").write_text(json.dumps(js)); print(js)
