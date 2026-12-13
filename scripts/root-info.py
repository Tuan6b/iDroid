#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Says what firmware a root made by `fwprep install` holds, for a log that may be public:
versions, the shared cache's UUID, files and slide info, the programs' names. No contents.

  scripts/root-info.py ROOT
"""
import os
import plistlib
import struct
import sys
import uuid

CACHES = ["private/preboot/Cryptexes/OS/System/Library/Caches/com.apple.dyld",
          "System/Library/Caches/com.apple.dyld"]


def cache(path):
    """The fields of a cache file's header that fwprep and ikernel read (dyld_cache_header)."""
    with open(path, "rb") as f:
        h = f.read(0x400)
        if h[:7] != b"dyld_v1":
            return None
        slides = []
        off, count = struct.unpack_from("<II", h, 0x138)
        for i in range(count if off else 0):
            f.seek(off + i * 56)
            m = struct.unpack("<5Q4I", f.read(56))
            if m[4]:
                f.seek(m[3])
                slides.append(struct.unpack("<I", f.read(4))[0])
    dyld, entry = struct.unpack_from("<QQ", h, 0x78)
    size, = struct.unpack_from("<Q", h, 0xE8)
    dynamic = struct.unpack_from("<QQ", h, 0x1F0)
    images = struct.unpack_from("<II", h, 0x1C0)
    mappings, = struct.unpack_from("<I", h, 0x10)
    return dict(magic=h[:16].rstrip(b"\0").decode(), uuid=uuid.UUID(bytes=h[0x58:0x68]).hex,
                header=mappings, slides=slides, dyld=dyld, entry=entry, size=size,
                dynamic=dynamic, images=images)


def main(root):
    for p in ["System/Library/CoreServices/SystemVersion.plist",
              "private/preboot/Cryptexes/OS/System/Library/CoreServices/SystemVersion.plist"]:
        try:
            with open(os.path.join(root, p), "rb") as f:
                v = plistlib.load(f)
            print(f"{p}: {v.get('ProductName')} {v.get('ProductVersion')} ({v.get('ProductBuildVersion')})")
        except OSError as e:
            print(f"{p}: {e.strerror}")
    for d in CACHES:
        d = os.path.join(root, d)
        if not os.path.isdir(d):
            continue
        for name in sorted(os.listdir(d)):
            p = os.path.join(d, name)
            c = cache(p) if name.startswith("dyld_shared_cache") else None
            line = f"{name}: {os.path.getsize(p)} bytes"
            if c:
                line += f", slide info {sorted(set(c['slides'])) or 'none'}"
            print(line)
            if c and name == "dyld_shared_cache_arm64e":
                print(f"  {c['magic']} uuid {c['uuid']}, header {c['header']:#x} bytes, dyld {c['dyld']:#x}"
                      f" entry {c['entry']:#x}, region {c['size']:#x}, dynamic {c['dynamic'][0]:#x}+"
                      f"{c['dynamic'][1]:#x}, {c['images'][1]} images")
    try:
        with open(os.path.join(root, "System/Library/Caches/idroid/identity")) as f:
            print("identity:", "; ".join(f.read().split("\n")))
    except OSError as e:
        print("identity:", e.strerror)
    try:
        with open(os.path.join(root, "System/Library/xpc/launchd.plist"), "rb") as f:
            v = plistlib.load(f)
        print("launchd.plist:", {k: len(x) if hasattr(x, "__len__") else x for k, x in v.items()})
    except Exception as e:
        print("launchd.plist:", e)
    for d in ["", "bin", "sbin", "usr/bin", "usr/sbin", "usr/lib", "usr/lib/system", "private/var", "Applications"]:
        try:
            print(f"/{d}:", " ".join(sorted(os.listdir(os.path.join(root, d)))))
        except OSError as e:
            print(f"/{d}: {e.strerror}")


if __name__ == "__main__":
    main(sys.argv[1])
