# 5 · The PCK loader

How an installed, unmodified engine boots a project from `/data/godot-games` instead of its bundled pack: the `launch.txt` ABI, the header guard, userdata mapping and the failure messages.

### 5.1 What it is

App `GDOT00001` (`IV0000-GDOT00001_00-GODOTPS4GPU00001`), built from the same engine with
`ps4_app=loader`. It boots the engine, then loads one external PCK. The installed 00.16
loader **does** contain the PSVR interface: the marker string `PS4 native HMD reprojection`
is present in `the shipped eboot (see docs/07)`, so
a any external PCK gets VR without any loader rebuild. (Verified on the packaged artifact, not
by memory.)

### 5.2 Rules (enforced, `port/engine/ps4/pack_ps4.cpp`)

- `/data/godot-games/launch.txt`, **≤ 1024 bytes**, UTF-8, optional BOM, one relative path.
- Rejected: absolute path, no `.pck` suffix, any byte `< 32` or `127`, backslash or colon,
  path components `.` or `..`.
- PCK header: magic `GDPC`, format version **2**, Godot major **4**, minor **≤ 3**, flag bit
  0 (encrypted directory) must be clear. Encrypted PCKs are not supported.
- On any failure the bundled demo loads instead, and the reason is exposed as
  `GODOT_PS4_PACK_STATUS`; the loader also appends it to `boot.log`.

### 5.3 Paths

| Purpose | Path |
|---|---|
| Game root | `/data/godot-games` |
| Project PCK | `/data/godot-games/<Name>/<Name>.pck` |
| Selector | `/data/godot-games/launch.txt` |
| Per-project save/user data | `/data/godot-userdata/<Name>/<Name>.pck/` (i.e. `<root>/<launch relative path>`) |
| Engine/Godot log | `<user dir>/logs/godot.log`, at most 1 MB; the run before is in `godot-previous.log` |
| Bootstrap log | `/data/opensaber/godot/boot.log` (loader) / `opensaber-boot.log` (standalone) |

The user dir is derived from the **relative launch path**, which is why the same PCK copied
under a different folder gets a fresh profile.

### 5.4 Transfer

Console is reachable over anonymous GoldHEN FTP `CONSOLE_IP:2121`. The bundle's
`tools/install_pck.py` checks the PCK header client-side (same rules as the
native loader), uploads the PCK and `launch.txt`, then re-downloads both and compares
SHA256. It is dry-run unless `--apply` is passed, because writing to the console needs the
operator's approval.

---

---

Next: [Build and package](06-build-and-package.md)
