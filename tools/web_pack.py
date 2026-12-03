"""Packs the face picker's thumbnails (src/thumbs/*, as thumb/<name>) into src/web.pack, which the
firmware embeds (src/web_assets.c). PlatformIO runs it before every build (extra_scripts in
platformio.ini); it only rewrites the pack when something changed. The page's pictures and fonts
(src/web/) go only into the Android app, which copies them as they are (android/app/build.gradle.kts):
the watch has no web server.

Format (little-endian): b"MPK1", u32 count, then per file: u8 name length, name (UTF-8), u32 offset,
u32 size; then the file data. Offsets count from the start of the pack.

    python tools/web_pack.py      # by hand, also fine
"""
import os
import struct


def build(root):
    names, blobs = [], []
    # the face picker's thumbnails (tools/face_thumbs.py) as thumb/<name>
    for folder, prefix in (("thumbs", "thumb/"),):
        src = os.path.join(root, "src", folder)
        if not os.path.isdir(src):
            continue
        for n in sorted(os.listdir(src)):
            if os.path.isfile(os.path.join(src, n)) and not n.startswith("."):
                names.append(prefix + n)
                blobs.append(open(os.path.join(src, n), "rb").read())
    head = b"MPK1" + struct.pack("<I", len(names))
    size = len(head) + sum(1 + len(n.encode()) + 8 for n in names)
    table, off = b"", size
    for n, b in zip(names, blobs):
        e = n.encode()
        table += struct.pack("<B", len(e)) + e + struct.pack("<II", off, len(b))
        off += len(b)
    pack = head + table + b"".join(blobs)
    out = os.path.join(root, "src", "web.pack")
    if not os.path.exists(out) or open(out, "rb").read() != pack:
        open(out, "wb").write(pack)
        print(f"web_pack: {len(names)} files, {len(pack) // 1024} KB -> src/web.pack")
    return out


try:  # run by PlatformIO as an extra script
    Import("env")  # noqa: F821
    build(env["PROJECT_DIR"])  # noqa: F821
except NameError:
    if __name__ == "__main__":
        build(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
