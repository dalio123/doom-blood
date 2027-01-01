"""pack_apple.py universal OUT X86_64 ARM64 | icns OUT PNG | zip OUT FOLDER : small jobs that Apple's tools do on a Mac."""
import os, stat, struct, sys, zipfile
job, out, rest = sys.argv[1], sys.argv[2], sys.argv[3:]
if job == "universal":
    head, body, at = struct.pack(">II", 0xcafebabe, len(rest)), b"", 16384
    for path in rest:
        data = open(path, "rb").read()
        cpu, sub = struct.unpack("<II", data[4:12])
        head += struct.pack(">IIIII", cpu, sub, at, len(data), 14)
        body += data + bytes(-len(data) % 16384)
        at = 16384 + len(body)
    open(out, "wb").write(head.ljust(16384, b"\0") + body)
    os.chmod(out, 0o755)
elif job == "icns":
    png = open(rest[0], "rb").read()
    open(out, "wb").write(b"icns" + struct.pack(">I", len(png) + 16) + b"ic10" + struct.pack(">I", len(png) + 8) + png)
elif job == "zip":
    # Keep links and permissions, which the frameworks need.
    base = os.path.dirname(os.path.abspath(rest[0]))
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
        for root, dirs, files in os.walk(rest[0]):
            for name in sorted(files + [d for d in dirs if os.path.islink(os.path.join(root, d))]):
                p = os.path.join(root, name)
                info = zipfile.ZipInfo(os.path.relpath(os.path.abspath(p), base), (2026, 1, 1, 0, 0, 0))
                info.create_system, info.compress_type = 3, zipfile.ZIP_DEFLATED
                mode = os.lstat(p).st_mode
                info.external_attr = (stat.S_IFLNK | 0o777 if os.path.islink(p) else stat.S_IFREG | (0o755 if mode & 0o100 else 0o644)) << 16
                z.writestr(info, os.readlink(p) if os.path.islink(p) else open(p, "rb").read())
