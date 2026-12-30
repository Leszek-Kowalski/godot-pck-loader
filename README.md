<div align="center">

# Godot · PS4 · PSVR

**A Godot 4.3 platform port for the PlayStation 4, a working PSVR driver, and a loader that runs
your own project from a plain `.pck` — on a stock engine, without rebuilding it per game.**

<sub>Vulkan via Mesa/RADV · `sceVideoOut` scanout · libSceHmd + libSceVrTracker + libSceMove · Godot XRInterface</sub>

![Godot 4.3](https://img.shields.io/badge/Godot-4.3--stable-478cbf?logo=godotengine&logoColor=white)
![Platform](https://img.shields.io/badge/platform-PS4%20%2F%20Orbis-003791?logo=playstation&logoColor=white)
![Renderer](https://img.shields.io/badge/renderer-Vulkan%20(Mesa%20RADV)-a41e22)
![VR](https://img.shields.io/badge/VR-PSVR%201152%C3%971296%20per%20eye-6f42c1)
![Status](https://img.shields.io/badge/status-experimental-orange)
![License](https://img.shields.io/badge/license-MIT%20%2B%20GPL--3.0%20tools-green)

</div>

![PS Move tracking in the headset: slot 0 is the left wand, slot 1 the right](docs/assets/move-tracking.png)

> **What this is.** A platform layer (`platform/ps4/`) bolted onto a pinned Godot 4.3-stable tree,
> a PSVR stack written against the Orbis libraries, and a loader app (`GDOT00001`) that boots the
> engine and then runs whichever Godot 4.x pack `/data/godot-games/launch.txt` names.
> **What this is not.** A Sony SDK build, a Unity/Proton wrapper, or a "4.7 support" claim —
> see [limits](docs/08-limitations.md) before you plan around it.

---

## What works

| Capability | State | Evidence |
|---|---|---|
| Engine boots, renders, displays on TV | **works** | 00.16, `boot.log` → `Entering Godot main loop` |
| Godot **4.0–4.3** project from external PCK | **works** | loader selects `launch.txt` pack on console |
| Head tracking, 6DoF | **works** | 00.15/00.16, headset confirmed |
| Stereoscopic render, 1152×1296 ×2, reprojection | **works** | 00.16 |
| Two PS Moves as `left_hand` / `right_hand` | **works** | 00.16, slot order not handedness |
| Move buttons / trigger as XR inputs | **works** | `XRTracker` input names in [docs/03](docs/03-ps-move-tracking.md) |
| Godot **4.7** projects | **no** | pack format moved v2 → v4; needs an engine port |
| GL Compatibility renderer | **no** | PS4 has no OpenGL here; Vulkan only |
| Encrypted PCKs, PCK v1 (Godot 3) | **no** | rejected by the loader guard, by design |

## How the pieces fit

```
  your project (Godot 4.3, Vulkan)
            │  export PCK/ZIP
            ▼
  ┌──────────────────────┐   FTP    ┌──────────────────────────────────────────┐
  │ tools/install_pck.py │ ───────► │ /data/godot-games/<Name>/<Name>.pck      │
  └──────────────────────┘          │ /data/godot-games/launch.txt             │
                                    └───────────────┬──────────────────────────┘
                                                    │ read at startup
   GDOT00001  (ps4_app=loader)  ────────────────────┘
     ├─ platform/ps4/godot_ps4.cpp      bootstrap, pack selection, user dir
     ├─ platform/ps4/pack_ps4.cpp       launch.txt + PCK header guard
     ├─ platform/ps4/psvr/xr_interface_psvr.cpp   XRServer "PSVR"
     │     ├─ hmd + tracker   libSceHmd / libSceVrTracker  (head, Moves)
     │     ├─ move            libSceMove                   (buttons)
     │     ├─ camera          libSceCamera                 (tracker frames)
     │     └─ compositor      libSceHmdReprojection        (owns scanout)
     └─ Mesa WSI bridge       VideoOut lease → VkSurface → stereo readback
```

The engine never knows your project exists: the pack is mounted through the normal
`FileAccessPack` path, so `res://` behaves exactly as it does on desktop.

## This fork: up to four DualShock 4 controllers

Upstream 00.16 reads only the controller of the user who started the app. This fork opens one
controller for every logged-in user, so Godot sees joypads 0 to 3.

- The user who started the app is joypad 0. Everyone keeps their number until they log out.
- Players can log in, log out and reconnect while the game runs.
- The console ties each controller to its own user, so every player needs a profile. Local profiles
  should be enough.
- `Input.start_joy_vibration()` works. The strong motor is the left one, the weak motor the right one.
- `Engine.get_singleton("PS4Pads").set_joy_light(device, color)` sets the light bar, because Godot 4.3 has no `Input.set_joy_light()` yet. Without it the pads keep the colors of the console.
- `package_diagnostic.py --flat` builds `GDOT00004` without the PSVR requirement. It installs next to
  the original `GDOT00001`.
- Building on ARM64 Linux in a container: [tools/container](tools/container/README.md).

**Status:** builds, packages and passes host tests with a fake console. Not run on a real PS4 yet.

## Quick start

**1 · Install the loader** — grab `Godot-GPU-Diagnostic-00.16.pkg` from
[Releases](https://github.com/HyperNfs/godot-pck-loader/releases) and install it with GoldHEN's package installer
(`/data/pkg` over FTP, then *Settings → Debug → Install*).

**2 · Export from Godot 4.3.** Renderer **Mobile** or **Forward+** (never GL Compatibility),
and for the pack use *Project → Export → PCK/ZIP*.

**3 · Push it to the console** (GoldHEN FTP is anonymous on port 2121):

```sh
export CONSOLE_IP=192.168.1.50          # your console
python3 tools/install_pck.py --pck MyGame.pck --name MyGame            # dry run
python3 tools/install_pck.py --pck MyGame.pck --name MyGame --apply    # upload + verify
```

The tool applies the same header guard as the console, uploads the pack and the selector, then
re-downloads both and compares SHA256. It writes nothing without `--apply`.

**4 · Launch the app and read the two logs**

```sh
ftp> get /data/opensaber/godot/boot.log
ftp> get /data/godot-userdata/MyGame/MyGame.pck/logs/godot.log
```

`boot.log` tells you if the pack was picked; `godot.log` tells you what the project did. A pack
that selects fine and then exits with `Main::setup returned 2` is almost always a
**non-Vulkan renderer** in `project.godot`.

## The pack contract

| Rule | Value |
|---|---|
| Selector | `/data/godot-games/launch.txt` — one relative path, ≤ 1024 bytes, UTF-8 |
| Pack path | `/data/godot-games/<Name>/<Name>.pck` |
| Header | magic `GDPC`, format **v2**, Godot major **4**, minor **≤ 3**, unencrypted |
| User data | `/data/godot-userdata/<Name>/<Name>.pck/` (derived from the selector path) |
| Rejected | absolute paths, `..`, backslash, colon, control bytes, non-`.pck` |
| On failure | bundled demo runs; reason in `GODOT_PS4_PACK_STATUS` and `boot.log` |

## Documentation

Each file stands alone — read the one you need.

| | Document | Covers |
|---|---|---|
| 1 | [Porting the engine](docs/01-ps4-platform-port.md) | platform files, the three patches, struct sizes to assert |
| 2 | [PSVR head tracking](docs/02-psvr-head-tracking.md) | `libSceHmd`/`libSceVrTracker` call order, FoV, quality gates |
| 3 | [PS Move tracking](docs/03-ps-move-tracking.md) | two Moves, slots, buttons, stale-pose policy |
| 4 | [Stereo + reprojection](docs/04-stereo-rendering.md) | eye atlas, per-eye tangents, compositor, frame checkpoint |
| 5 | [The PCK loader](docs/05-pck-loader.md) | selector ABI, guard rules, paths, failure messages |
| 6 | [Build & package](docs/06-build-and-package.md) | scons, `create-fself`, SFO flags, "corrupted data" fix |
| 7 | [Verification](docs/07-verification.md) | what ran, on which build, and what the logs look like |
| 8 | [Limits](docs/08-limitations.md) | 4.7, OpenGL, encrypted packs, tracking caveats |
| 9 | [Reuse this for another port](docs/09-reuse-for-other-ports.md) | swap app name, title id, engine version, or container format |

## Build from source

```sh
git clone --depth 1 -b 4.3-stable https://github.com/godotengine/godot ~/godot-4.3
ln -s "$PWD/port/engine/ps4" ~/godot-4.3/platform/ps4
cd ~/godot-4.3 && git apply /path/to/port/engine/patches/godot-4.3-*.patch

scons platform=ps4 ps4_app=loader target=template_debug \
      debug_symbols=no optimize=size lto=none -j3        # → bin/godot.ps4.template_debug.x86_64.elf
```

Requires the [OpenOrbis toolchain](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain), a Mesa
build for Orbis, and `orbis-compat`. Packaging is `port/engine/package_diagnostic.py`; the
`--paid 0x3800000000000011 --sdkver 0x05508001` flags are mandatory or the console calls the
package corrupted. Full recipe: [docs/06](docs/06-build-and-package.md).

## Repository layout

```
port/engine/ps4/          the platform layer (OS, display server, pack bootstrap, joypad, TLS)
port/engine/ps4/psvr/     PSVR driver: hmd, tracker, camera, move, reproj, compositor, XRInterface
port/engine/mesa/         WSI hand-off from Mesa to the engine, PSVR image descriptor
port/engine/patches/      engine / Mesa / create-fself / compat patches, one per file changed
port/engine/package_diagnostic.py   loader packager (TITLE_ID GDOT00001)
port/tests/               native + headless suites, mocks for every Orbis library used
examples/godot-psvr-starter/        minimal XR project: boot gate, rig, exported-preset
tools/install_pck.py      PCK → console with header guard, readback and SHA256 verification
docs/                     the nine documents above
```

## Credits

- [Godot Engine](https://godotengine.org) 4.3-stable — MIT.
- [OpenOrbis PS4 Toolchain](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain) — GPL-3.0; the
  packaged SELF is built with it, sources included here.
- [ALVR-PS4](https://github.com/PlayStationVR/ALVR-PS4) — MIT; the PS Move tracking approach
  (commit `3889e303`) is derived from it, notice retained in `port/engine/ps4/psvr/LICENSE.txt`.
- Mesa RADV — MIT; the PS4 Vulkan ICD and the shared VideoOut display lease.

## License

Code in this repository is **MIT** unless a file says otherwise; see [LICENSE](LICENSE); third-party components are listed in [THIRD_PARTY.md](THIRD_PARTY.md).
The toolchain and the Sony system modules staged during packaging are **not** MIT — read
[docs/08](docs/08-limitations.md) before redistributing a package.

<div align="center"><sub>Built on a PS4, on a phone, with more FTP than anyone should need.</sub></div>
