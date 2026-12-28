#!/usr/bin/env python3
"""Exported Godot PCK -> PS4 console, through the installed GDOT00048 PCK loader.

Dry run by default: prints exactly what it would send, including the selector that would be
overwritten. Pass --apply to write. Nothing else on the console is touched: one PCK file plus
/data/godot-4.8-games/launch.txt.

    python3 tools/install_pck.py --pck YourGame.pck --name YourGame
    python3 tools/install_pck.py --pck YourGame.pck --name YourGame --apply

CONSOLE_IP must be set (GoldHEN FTP, anonymous) or pass --host.
"""
from __future__ import annotations

import argparse
import ftplib
import hashlib
import os
import sys
from io import BytesIO
from pathlib import Path

GAMES_ROOT = "/data/godot-4.8-games"
PCK_MAGIC = b"GDPC"
PCK_VERSIONS = (2, 3, 4)
UNSAFE = b"\\:"


def check_pck(path: Path) -> bytes:
    """Same rules the console loader enforces in port/engine/ps4/pack_ps4.cpp."""
    data = path.read_bytes()
    if len(data) < 100:
        raise SystemExit(f"PCK too small: {path}")
    if data[:4] != PCK_MAGIC:
        raise SystemExit("Not a Godot PCK (magic != GDPC). Export PCK/ZIP, not a zip.")
    version, major, minor = (int.from_bytes(data[i:i + 4], "little") for i in (4, 8, 12))
    if version not in PCK_VERSIONS:
        hint = " (a Godot 3 pack)" if version == 1 else ""
        raise SystemExit(f"PCK format {version}{hint}; the PS4 engine reads v2 to v4.")
    if major != 4 or minor > 8:
        raise SystemExit(f"PCK is Godot {major}.{minor}; the PS4 engine is Godot 4.8 (minor <= 8).")
    if int.from_bytes(data[20:24], "little") & ~2:
        raise SystemExit("Encrypted or unsupported PCK flags; export without encryption.")
    return data


def check_name(name: str) -> str:
    if not name or name in (".", "..") or any(c in name for c in "\\:" ) or any(ord(c) < 32 for c in name):
        raise SystemExit(f"Unsafe folder name: {name!r}")
    return name


def fetch(ftp: ftplib.FTP, remote: str) -> bytes:
    buffer = BytesIO()
    ftp.retrbinary(f"RETR {remote}", buffer.write)
    return buffer.getvalue()


def connect(host: str, port: int) -> ftplib.FTP:
    ftp = ftplib.FTP()
    ftp.connect(host, port, timeout=30)
    ftp.login()
    return ftp


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--pck", type=Path, required=True)
    parser.add_argument("--name", help="folder under /data/godot-4.8-games (default: PCK stem)")
    parser.add_argument("--apply", action="store_true")
    parser.add_argument("--host", default=os.environ.get("CONSOLE_IP"))
    parser.add_argument("--port", type=int, default=2121)
    args = parser.parse_args()

    pck = args.pck.resolve()
    data = check_pck(pck)
    name = check_name(args.name or pck.stem)
    digest = hashlib.sha256(data).hexdigest()
    launch = f"{name}/{name}.pck\n"
    remote_pck = f"{GAMES_ROOT}/{name}/{name}.pck"

    print(f"local    {pck}  {len(data)} bytes  sha256={digest}")
    print(f"remote   {remote_pck}")
    print(f"selector {GAMES_ROOT}/launch.txt  <- {launch.strip()!r}")

    if not args.apply:
        print("dry run; add --apply to upload")
        return 0
    if not args.host:
        raise SystemExit("set CONSOLE_IP or pass --host")

    ftp = connect(args.host, args.port)
    try:
        current = fetch(ftp, f"{GAMES_ROOT}/launch.txt").decode(errors="replace").strip()
        if current:
            print(f"selector was {current!r} (replaced)")
    except ftplib.error_perm:
        pass
    for folder in (GAMES_ROOT, f"{GAMES_ROOT}/{name}"):
        try:
            ftp.mkd(folder)
        except ftplib.error_perm:
            pass  # already present
    ftp.storbinary(f"STOR {remote_pck}", BytesIO(data))
    ftp.storbinary(f"STOR {GAMES_ROOT}/launch.txt", BytesIO(launch.encode()))
    ftp.quit()

    verify = connect(args.host, args.port)
    try:
        if hashlib.sha256(fetch(verify, remote_pck)).hexdigest() != digest:
            raise SystemExit("Readback SHA256 mismatch; the PCK on the console is NOT trusted.")
        if fetch(verify, f"{GAMES_ROOT}/launch.txt").decode(errors="replace").strip() != launch.strip():
            raise SystemExit("launch.txt readback mismatch.")
    finally:
        verify.quit()
    print("readback verified: pck sha256 + launch.txt match")
    print("next: launch GDOT00048, then read /data/opensaber/godot/boot.log over FTP")
    return 0


if __name__ == "__main__":
    sys.exit(main())
