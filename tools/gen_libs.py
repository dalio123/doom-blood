#!/usr/bin/env python3
"""gen_libs.py PACKAGE.blood OUTDIR: write .def files for the import libraries this port needs
beyond the ones Blood's own runtime uses, for cross-building without the Windows SDK."""
import re, sys
syms = re.findall(r'^\s+"(\w+)",$', open(sys.argv[1]).read(), re.M)
gdi = {"GetStockObject", "SetStretchBltMode", "StretchDIBits", "PatBlt"}
kernel = {"GetModuleHandleW", "GetProcAddress", "GetModuleFileNameW", "GetProcessHeap", "HeapAlloc", "RtlMoveMemory",
          "QueryPerformanceCounter", "QueryPerformanceFrequency", "Sleep", "ExitProcess"}
out = {"user32": [], "gdi32": [], "winmm": [], "comdlg32": []}
for s in syms:
    if s in kernel or s == "memcpy": continue
    lib = "gdi32" if s in gdi else "winmm" if s.startswith(("waveOut", "timeBegin")) else "comdlg32" if s == "GetOpenFileNameW" else "user32"
    out[lib].append(s)
for lib, names in out.items():
    open(f"{sys.argv[2]}/{lib}.def", "w").write(f"LIBRARY {lib}.dll\nEXPORTS\n" + "".join(f"    {n}\n" for n in names))
