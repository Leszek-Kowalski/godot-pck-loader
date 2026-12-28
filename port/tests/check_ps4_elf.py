"""Assert console ELF/SELF-conversion prerequisites; does not prove a console boot."""
from pathlib import Path
import struct
import subprocess
import sys

assert len(sys.argv) == 2, "usage: check_ps4_elf.py path/to/godot.elf"
path = Path(sys.argv[1])
size = path.stat().st_size
with path.open("rb") as file:
    header = file.read(64)
    assert header[:7] == b"\x7fELF\x02\x01\x01", "Expected little-endian ELF64"
    fields = struct.unpack_from("<HHIQQQIHHHHHH", header, 16)
    elf_type, machine, version, entry, phoff = fields[:5]
    phentsize, phnum = fields[8:10]
    assert elf_type in (3, 0xFE10) and (machine, version) == (62, 1), "Expected x86_64 PIE or converted PS4 executable"
    assert phentsize == 56 and phoff + phnum * phentsize <= size
    file.seek(phoff)
    programs = [struct.unpack("<IIQQQQQQ", file.read(56)) for _ in range(phnum)]
    shoff, shentsize, shnum = fields[5], fields[10], fields[11]
    assert shentsize == 64 and shoff + shnum * shentsize <= size, "Invalid section table"
    file.seek(shoff)
    sections = [struct.unpack("<IIQQQQIIQQ", file.read(64)) for _ in range(shnum)]
loads = [program for program in programs if program[0] in (1, 0x61000010)]
assert loads, "Missing loadable segments"
for _, flags, offset, address, _, file_size, memory_size, alignment in loads:
    assert offset % 0x4000 == address % 0x4000 == 0, "Unaligned PS4 load segment"
    assert file_size <= memory_size and offset + file_size <= size
assert any(p[1] & 1 and p[3] <= entry < p[3] + p[6] for p in loads), "Entry not executable"
assert any(p[0] == 7 and p[6] > 0 for p in programs), "Missing native TLS segment"
assert all(p[7] == 32 for p in programs if p[0] == 7), "Link TLS at 32-byte alignment to match create-fself; changing alignment after linking breaks thread offsets"
for section in sections:
    _, kind, flags, address, _, length, *_ = section
    if kind == 8 and flags & 2 and not flags & 0x400 and length:
        assert any(p[1] & 2 and p[3] <= address and address + length <= p[3] + p[6] for p in loads), (
            f"NOBITS section {address:#x}..{address + length:#x} exceeds RW load memory; check BSS alignment padding")
if elf_type == 3:
    listing = subprocess.check_output(["llvm-readelf", "-S", str(path)], text=True)
    assert ".symtab" in listing, "FSELF conversion needs the ordinary symbol table"
    undefined = subprocess.check_output(["llvm-nm", "-D", "-u", str(path)], text=True)
    assert not any(line.split()[-1] == "_exit" for line in undefined.splitlines() if line.strip()), "libkernel _exit causes SIGSYS; include the native process exit hook"
    assert not any(line.split()[-1] == "access" for line in undefined.splitlines() if line.strip()), "libkernel access() misses existing files; include access_ps4.cpp"
    for optional in ("_ZTH", "ZSTD_trace_", "sceKernelInternalMemoryGetAvailableSize"):
        assert optional not in undefined, "Unresolved optional hook would become a false FSELF import"
print(f"Native ELF checks passed: type {elf_type:#x}, x86_64, {len(loads)} aligned loads, executable entry, TLS and complete BSS ({size} bytes)")
