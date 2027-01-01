"""pack_apk.py BASE.apk classes.dex LIB_FOLDER OUT.apk : add code and libraries, stored on 16 KB pages so Android can map them."""
import os, sys, zipfile
base, dex, libs, out = sys.argv[1:]
with zipfile.ZipFile(base) as src, zipfile.ZipFile(out, "w") as z:
    def add(name, data, stored, align=4):
        info = zipfile.ZipInfo(name, (2026, 1, 1, 0, 0, 0))
        info.compress_type = zipfile.ZIP_STORED if stored else zipfile.ZIP_DEFLATED
        if stored:
            start = z.fp.tell() + 30 + len(name.encode())
            pad = -start % align
            while 0 < pad < 6: pad += align
            # Android's own kind of extra field holds the padding: tag, length, the alignment, then zeros.
            if pad: info.extra = b"\x35\xd9" + (pad - 4).to_bytes(2, "little") + align.to_bytes(2, "little") + bytes(pad - 6)
        z.writestr(info, data)
    for i in src.infolist(): add(i.filename, src.read(i), i.filename == "resources.arsc" or i.compress_type == zipfile.ZIP_STORED)
    add("classes.dex", open(dex, "rb").read(), False)
    for root, _, files in sorted(os.walk(libs)):
        for f in sorted(files):
            p = os.path.join(root, f)
            add("lib/" + os.path.relpath(p, libs), open(p, "rb").read(), True, 16384)
