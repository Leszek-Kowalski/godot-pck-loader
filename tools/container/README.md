# Building the four-controller loader in a container

Needs about 6 GB of disk. Works on ARM64 and x86-64 Linux.

```sh
# Fallback demo, exported with the stock Godot 4.8 editor on the host
godot --headless --path port/demo-3d --export-pack "Resource pack" "$PWD/builds/demo.pck"

podman build -t ps4build tools/container
podman run --rm -v ps4home:/root -v "$PWD":/loader ps4build bash /loader/tools/container/build.sh /loader/builds/demo.pck
```

The package lands in `builds/<version>/GDOT00048-<version>.pkg`.

To ship a game as its own application, run the last step again with its PCK:

```sh
python3 port/engine/package_diagnostic.py --flat --demo-pck Game.pck --title-id GAME00001 --title "My Game"
```

`build.sh` expects an empty `/root` volume. It has been run end to end on x86-64 Ubuntu 24.04 in 17 minutes with
`JOBS=6`. The same steps, run one by one, also worked on ARM64.
