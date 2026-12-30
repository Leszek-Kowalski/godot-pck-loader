# 10 · Godot 4.8

This branch builds the loader from Godot **4.8-stable** (`6b1d992`). The older documents describe the
4.3 port; the platform layer works the same way, and only the differences are listed here.

| Area | What changed in the engine | What changed here |
|---|---|---|
| Display server | Enums moved to `DisplayServerEnums`, headers to `servers/display/`, a parent window argument | `display_server_ps4.*` |
| OS | `get_user_data_dir()` takes the directory from the project | `os_ps4.h` |
| Input | More buttons in `JoyButton`, `JoypadFeatures` tells the game what a pad can do | `joypad_ps4.*` reports vibration and the light bar, so `Input.set_joy_light()` works |
| Audio | `AudioDriver` has its own header | `audio_driver_ps4.h` |
| XR | Camera projections and offsets, `RenderingServerTypes::BlitToScreen` | `psvr/xr_interface_psvr.*`, compiled only |
| Packs | Format 4 with the file index at the end | `pack_ps4.cpp` accepts Godot 4.0-4.8 and formats 2 to 4 |
| Options | Templates refuse `--main-pack` unless built with `disable_path_overrides=no` | `detect.py` sets it; without it an external pack gives a black screen and `Main::setup returned 31` |
| Files | `FileAccess::exists()` calls `access()`, which fails on the console | `access_ps4.cpp` answers through `stat()` |
| Pipeline cache | The saved file is longer than its header says, so the next start rejects it | `godot-4.8-pipeline-cache-size.patch` cuts the unused end |
| Physics | Jolt is part of the engine and refuses unknown platforms | `godot-4.8-jolt-platform.patch` |

The app is `GDOT00048` and installs next to the 4.3 loader. It has separate folders:

- `/data/godot-4.8-games/launch.txt` names the pack to run. Without that file the loader reads `/data/godot-games/launch.txt`, so one pack can serve both loaders (see below),
- `/data/godot-4.8-userdata/boot.log` tells which pack was chosen and how far the start got,
- `/data/godot-4.8-userdata/<game>/logs/godot.log` is the engine log, with `bundled` as the game when the pack inside the pkg runs.

`boot.log` starts again when it is over 256 KB. `godot.log` stops at 1 MB, and the log of the run before is kept as `godot-previous.log`.

**One pack for 4.3 and 4.8.** Export it with Godot 4.3, because that loader accepts only format 2. Export scripts as text (`script_export_mode=0`), because each version has its own compiled form. Before exporting, add `"is_abstract": false` and `"is_tool": false` to every entry of `.godot/global_script_class_cache.cfg`, or 4.8 skips all named classes.

The build is the same as before: [tools/container](../tools/container/README.md).

**Status (28 December 2026):** starts and plays a game on a PS4 Pro with firmware 12.00. PSVR code has never been run in this version.
