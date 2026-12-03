"""Takes the previews the app shows (src/web/fxN.webp for each face, alarmN.webp for each alarm
animation) from a real watch, all over the USB serial console (COM7): the screenshots come from the
console's "sershot". It also makes the face picker's thumbnails (tools/face_thumbs.py, src/thumbs/).
Run it after adding a face or an alarm animation, then rebuild (the firmware packs src/web/ through
tools/web_pack.py; the app copies it).

    python tools/web_previews.py                # everything
    python tools/web_previews.py --faces 25     # only face 25
    python tools/web_previews.py --alarms       # only the alarm animations
    python tools/web_previews.py --port COM7

The watch restarts when the session opens (as in the tests). Its face, automatic change and alarm 0
are put back as they were. The alarm previews need at least one alarm on the watch. A screenshot
over the console takes some seconds (the frame goes as hexadecimal text).
"""
import argparse
import json
import os
import re
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tests"))
from clocklib import fx_live  # noqa: E402
from clocklib.board import SerialSession  # noqa: E402
from PIL import Image  # noqa: E402

import face_thumbs  # noqa: E402

OUT = os.path.join(ROOT, "src", "web")
SIZE = (274, 336)  # the wide canvas: what most faces draw; native 410x502 frames are scaled to it
CUSTOM = 28  # Mis esferas: each person's own background, nothing to preview


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", default="COM7")
    ap.add_argument("--faces", type=int, nargs="*", help="only these face numbers")
    ap.add_argument("--alarms", action="store_true", help="only the alarm animations")
    a = ap.parse_args()
    s = SerialSession(a.port)
    s.read_until(r"Advertising as|Quiet for", 40)

    def cmd(c, wait=0.5):
        s.send(c)
        end = time.time() + wait
        while time.time() < end:
            s._read()

    def ask(c, name, timeout=10):
        """Sends a console command that answers "<name> {json}" and returns the JSON."""
        m = s.mark()
        s.send(c)
        return json.loads(s.read_until(name + r" (\{.*\})\r?\n", timeout, m).group(1))

    def shot():
        """The last frame over the console: "sershot W H", then rows of RGB565 in hex, byte-swapped
        (the panel's order), then "sershot end"."""
        m = s.mark()
        s.send("sershot")
        head = s.read_until(r"sershot (\d+) (\d+)\r?\n", 15, m)
        end = s.read_until(r"sershot end", 120, head.end())
        w, h = int(head.group(1)), int(head.group(2))
        rows = [r for r in s.text[head.end():end.start()].split() if re.fullmatch(r"[0-9a-f]{%d}" % (w * 4), r)]
        assert len(rows) == h, f"screenshot cut short: {len(rows)} of {h} rows"
        data = bytearray()
        for r in rows:
            data += bytes.fromhex(r)  # the panel's order: each pixel ends up RGB565 little-endian
        img = Image.frombuffer("RGB", (w, h), _rgb(data, w * h), "raw", "RGB", 0, 1)
        return img.resize(SIZE, Image.LANCZOS)

    save = lambda im, name: (im.save(os.path.join(OUT, name), "WEBP", quality=78, method=6), print("  ", name))
    cmd("ui home", 6)  # past the 5 s boot splash (main.c, SPLASH_MS), on the face
    st = ask("status", "status")
    done = set()
    try:
        if not a.alarms:
            cmd("auto 0")
            for i in fx_live():
                if i == CUSTOM or (a.faces and i not in a.faces):
                    continue
                cmd(f"fx {i}", 2.5)
                save(shot(), f"fx{i}.webp")
                done.add(i)
        if a.alarms or not a.faces:
            al = ask("alarms", "alarms")
            if not al["list"]:
                print("No alarms on the watch: create one to take the alarm previews")
            else:
                a0 = al["list"][0]
                cmd("alarm 0 label")  # no label: the ringing screen says ALARMA
                for k in range(len(al["anims"])):
                    cmd(f"alarm 0 anim {k}")
                    cmd("alarm 0 test", 3.5)
                    save(shot(), f"alarm{k}.webp")
                    cmd("ui tap 320 390", 3.5)  # Stop
                cmd(f"alarm 0 anim {a0['a']}")
                cmd("alarm 0 label " + a0["l"])
        if done:
            face_thumbs.build(done)  # and the face picker's thumbnails from them
    finally:
        cmd(f"fx {st['fx']}")
        cmd(f"auto {st.get('auto', 0)}")
        s.close()


def _rgb(data, n):
    """RGB565 little-endian -> RGB888."""
    out = bytearray(n * 3)
    for i in range(n):
        v = data[2 * i] | data[2 * i + 1] << 8
        out[3 * i] = (v >> 11) * 255 // 31
        out[3 * i + 1] = (v >> 5 & 63) * 255 // 63
        out[3 * i + 2] = (v & 31) * 255 // 31
    return bytes(out)


if __name__ == "__main__":
    main()
