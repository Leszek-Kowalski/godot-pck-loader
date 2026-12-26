# Building the four-controller loader in a container

Needs about 6 GB of disk. Built on an Apple M1 with Podman (ARM64 Linux container).

```sh
# Fallback demo, exported with the stock Godot 4.3 editor on the host
godot --headless --path port/demo-3d --export-pack "Resource pack" "$PWD/builds/demo.pck"

podman build -t ps4build tools/container
podman run --rm -v ps4home:/root -v "$PWD":/loader ps4build bash /loader/tools/container/build.sh /loader/builds/demo.pck
```

The package lands in `builds/<version>/GDOT00004-<version>.pkg`.

To ship a game as its own application, run the last step again with its PCK:

```sh
python3 port/engine/package_diagnostic.py --flat --demo-pck Game.pck --title-id GAME00001 --title "My Game"
```

`build.sh` merges the steps that produced 00.17. It expects an empty `/root` volume and has not
been run end to end as one script yet.
