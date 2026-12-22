#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Project GreenJade contributors
#
# Pack userspace ELFs into the "gjblobs" boot module (kernel/boot/blob_store.c).
#   make-blob-archive.py OUT name=path [name=path ...]
import struct
import sys

MAGIC = b"GJBLOB1\0"
ALIGN = 4096


def main(argv):
    if len(argv) < 3:
        sys.exit("usage: make-blob-archive.py OUT name=path ...")
    out = argv[1]
    entries = []
    for arg in argv[2:]:
        name, path = arg.split("=", 1)
        with open(path, "rb") as fh:
            data = fh.read()
        if not data or len(name) >= 32:
            sys.exit("make-blob-archive: bad entry " + arg)
        entries.append((name.encode("ascii"), data))
    head = 16 + 48 * len(entries)
    off = (head + ALIGN - 1) // ALIGN * ALIGN
    table = bytearray()
    body = bytearray()
    start = off
    for name, data in entries:
        table += struct.pack("<32sQQ", name, off, len(data))
        pad = (-len(data)) % ALIGN
        body += data + b"\0" * pad
        off += len(data) + pad
    blob = MAGIC + struct.pack("<II", len(entries), 0) + table
    blob += b"\0" * (start - len(blob)) + body
    with open(out, "wb") as fh:
        fh.write(blob)


if __name__ == "__main__":
    main(sys.argv)
