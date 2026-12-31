#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""APM-5's site: fm1-base's (the installer, the manual, the emulator), with this folder's front page, look and the app.

  site/make.py VERSION APK DEMO_MP3 FILM_MP4 OUT_DIR      after ./build.sh --release VERSION and ./build.sh --web --release VERSION"""
import base64, hashlib, json, re, shutil, subprocess, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent; ROOT = HERE.parent
TESTED = "In a simulator, on an emulation of the FM-1's chip, and the app against the same firmware. Earlier versions have been played on a real FM-1 and phone; {{VERSION}} has not been confirmed there yet."
MARK = '<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M2 2h9v20H2z" fill="currentColor"/><path d="M14.25 3.25h6.5v17.5h-6.5z" fill="none" stroke="currentColor" stroke-width="2.5"/></svg>'
version, apk, demo, film, out = sys.argv[1], *map(Path, sys.argv[2:6])
read = lambda n: (HERE / n).read_text(encoding="utf-8")
def once(s, a, b, n=1):
    assert s.count(a) >= 1 and (n is None or s.count(a) == n), f"{s.count(a)} x {a[:70]!r}"
    return s.replace(a, b)
subprocess.run([sys.executable, str(ROOT / "base/tools/make_site.py"), str(ROOT / "app"), str(ROOT / f"app/build/apm-5-{version}.fwsc"), version, str(out)], check=True)
shutil.rmtree(out / "emu/o2", ignore_errors=True)
(out / "app").mkdir(); name = apk.name; shutil.copy(apk, out / "app" / name); shutil.copy(demo, out / "app/demo.mp3"); shutil.copy(film, out / "app/apm-5.mp4"); shutil.copytree(HERE / "img", out / "img")
val = {"TESTED": TESTED, "VERSION": version, "PKG": f"apm-5-{version}.fwsc", "APK": name, "APKSIZE": str(round(apk.stat().st_size / 1024)), "APKSHA": hashlib.sha256(apk.read_bytes()).hexdigest(), "REPO": "https://github.com/fresh10160-png/apm5", "SITE": "https://fresh10160-png.github.io/apm5/", "DEMO": json.dumps(json.loads(read("demo.json"))), "MARK": MARK}
def fill(s):
    for k, v in val.items(): s = s.replace("{{" + k + "}}", v)
    assert "{{" not in s, re.findall(r"\{\{\w+\}\}", s)
    return s
theme = lambda up: read("theme.css").replace("FONTS", up + "fonts").replace("IMG", up + "img")
(out / "index.html").write_text(fill(read("index.html").replace("/*THEME*/", theme("")).replace("/*PANEL*/", read("panel.js"))), encoding="utf-8")
# the installer: the base's script as it is, its words where APM-5 has more to say, around this folder's page
p = out / "install/index.html"; s = p.read_text(encoding="utf-8")
script = s[s.index('<script type="module">'):s.index("</script>", s.index('<script type="module">')) + 9]
en = script.index("  en: {"); head, en = script[:en], script[en:]
en = once(en, 'confirmbak: "Installing can lose what APM-5 has saved."', 'confirmbak: "Installing can lose sounds and patterns saved on the FM-1, by APM-5 or by the firmware on it now. That firmware\'s own page may offer a backup."')
en = once(en, 'reboot: "Restarting", done: "Done"', 'reboot: "Restarting", done: "Done. APM-5 is on the FM-1. That is one half. The other is the app on your phone."')
en = once(en, 'close other apps and browser tabs that use MIDI (another firmware\'s installer or editor)', 'close the APM-5 app and any other app or browser tab that uses MIDI')
en = once(en, "screen shows UPDATING and a bar, or stays dark", "screen shows UPDATING and sixteen steps that fill, or stays dark")
script = head + en
body = fill(read("install.html"))
for i in set(re.findall(r'\$\("([\w-]+)"\)', script)): assert f'id="{i}"' in body, f"installer: no #{i}"
p.write_text('<!doctype html>\n<!-- SPDX-License-Identifier: MPL-2.0. The script: Copyright (C) 2026 Charles Vestal, Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments (fm1-base, web/installer.html) -->\n<html lang="en">\n<head>\n<meta charset="utf-8">\n<meta name="viewport" content="width=device-width, initial-scale=1">\n<title>Install APM-5</title>\n<meta name="description" content="Put APM-5 on an M-VAVE FM-1 from Chrome or Edge, and its app on an Android phone.">\n<meta name="theme-color" content="#27506d">\n<style>\n'
             + theme("../") + read("install.css") + "</style>\n</head>\n" + body + script + "\n<script>\n" + read("panel.js") + read("install.js") + "</script>\n</body>\n</html>\n", encoding="utf-8")
# the manual, in the same colours
p = out / "manual/index.html"; s = p.read_text(encoding="utf-8")
s = re.sub(r"--paper: #\w+; --sheet: #\w+; --rule: #\w+; --ink: #\w+; --muted: #\w+;", "--paper: #e9ecf2; --sheet: #d9dee8; --rule: #b3bccb; --ink: #193850; --muted: #465364;", s)
s = re.sub(r"--hot: #\w+; --hot-t: #\w+; --cool: #\w+; --cool-t: #\w+;", "--hot: #e8a238; --hot-t: #f6e2bd; --cool: #e8a238; --cool-t: #f6e2bd;", s); s = re.sub(r"--hot-ink: #\w+;", "--hot-ink: #8f5608;", s)
s = once(s, "</style>", 'figure.shot { flex-basis: 100%; } figure.shot img { width: 100%; image-rendering: auto; border-radius: 8px; box-shadow: none; } figure.shot img[src$="fm1.png"] { width: 280px; image-rendering: pixelated; } figcaption { max-width: none; } td:first-child { font-weight: 700; padding-right: 1.2rem; }\n</style>', None)
# the pages in the order the front page has them
s = once(s, '<a href="../emu/">Emulator</a><a href="../install/">Install</a>', '<a href="../install/">Install</a><a href="../emu/">Emulator</a>')
# the way in: the chapters, before the first one
heads = re.findall(r'<h2 id="([^"]+)">(.*?)</h2>', s); assert heads[0][0] == "install", heads
s = once(s, '<h2 id="install">', '<nav class="contents" aria-label="Contents"><h2 id="contents">Contents</h2><ol>' + "".join(f'<li><a href="#{i}">{t}</a></li>' for i, t in heads) + '</ol></nav>\n<h2 id="install">')
p.write_text(s, encoding="utf-8")
# the emulator, in the same colours, whatever the browser's theme, with a way home
p = out / "emu/index.html"; s = p.read_text(encoding="utf-8")
s = once(s, "</style>", ':root, :root:not([data-theme="light"]) { --ground: #193850; --ink: #f3f6fa; --muted: #c4d5e4; --rule: #3a5c76; --accent: #e8a238; --teal: #e8a238; --card: #122b40; --bad: #ff9a8f; --focus: #ffd28a; color-scheme: dark; }\n</style>', None)
s = once(s, "<h1>APM-5</h1>", '<p><a href="../">APM-5</a></p>\n  <h1>The FM-1 half, in the browser</h1>\n  <p>The same code the FM-1 runs. The phone\'s panel is not here: it needs the app and a real FM-1.</p>')
p.write_text(s, encoding="utf-8")
# the fonts inside the pages, and nothing drawn before they are ready: no other font shows, first or later
def fonts(narrow, more=""):
    face = lambda family, weight, f: f'@font-face {{ font-family: {family}; font-weight: {weight}; font-display: block; src: url(data:font/woff2;base64,{base64.b64encode((out / "fonts" / (f + ".woff2")).read_bytes()).decode()}) format("woff2"); }}\n'
    return ("<style>\n" + face("Barlow", 400, "Barlow-400") + face("Barlow", 600, "Barlow-600") + (face(narrow, 600, "BarlowSemiCondensed-600") + face(narrow, 700, "BarlowSemiCondensed-700") if narrow else "")
            + "code, kbd, pre, textarea { font-family: inherit !important; } ::file-selector-button { font: inherit; }\n.wait body { visibility: hidden; }\n" + more + "</style>\n"
            '<script>(d => { const c = d.documentElement.classList, go = () => c.remove("wait"); c.add("wait"); setTimeout(go, 1000); Promise.all([...d.fonts].map(f => f.load())).then(go, go); })(document);</script>\n')
for page, narrow, more in (("index.html", "BarlowSC", ""), ("install/index.html", "BarlowSC", ""), ("manual/index.html", None, 'html body { font-family: Barlow, "Helvetica Neue", Helvetica, Arial, sans-serif; }\n'),
                           ("emu/index.html", "'Barlow Semi Condensed'", ""), ("backup/index.html", "'Barlow Semi Condensed'", "")):
    p = out / page
    if not p.exists(): continue
    s = p.read_text(encoding="utf-8").replace('<link rel="stylesheet" href="../fonts/fonts.css">\n', "").replace(" → ", " > "); assert "<style>" in s, page
    p.write_text(s.replace("<style>", fonts(narrow, more) + "<style>", 1), encoding="utf-8")
print("site:", sum(f.stat().st_size for f in out.rglob("*") if f.is_file()) // 1024, "KB")
