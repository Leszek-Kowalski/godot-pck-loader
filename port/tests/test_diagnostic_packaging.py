"""Guard against missing shell assets and the SDK's required runtime pair."""
from pathlib import Path
import importlib.util
import tempfile

engine = Path(__file__).resolve().parents[1] / "engine"
spec = importlib.util.spec_from_file_location("package_diagnostic", engine / "package_diagnostic.py")
packaging = importlib.util.module_from_spec(spec)
spec.loader.exec_module(packaging)
packaging.check_icon(engine / "assets/icon0.png", (512, 512))
packaging.check_icon(engine / "assets/save_data.png", (228, 128))
with tempfile.TemporaryDirectory() as directory:
    path = Path(directory) / "icon0.png"
    for contents, expected_error in ((None, FileNotFoundError), (b"", ValueError), (b"not a PNG", ValueError)):
        if contents is not None:
            path.write_bytes(contents)
        try:
            packaging.check_icon(path, (512, 512))
        except expected_error:
            pass
        else:
            raise AssertionError("Invalid/missing icon accepted")
    path.write_bytes((engine / "assets/icon0.png").read_bytes())
    try:
        packaging.check_icon(path, (64, 64))
    except ValueError:
        pass
    else:
        raise AssertionError("Wrong icon dimensions accepted")
assert packaging.PSVR_ATTRIBUTE == (1 << 14) | (1 << 26), "Package must advertise/require PSVR, matching the native prototype"
assert packaging.FLAT_CONTENT_ID[7:16] == "GDOT00004", "Flat loader must not replace the headset loader"
assert len(packaging.FLAT_CONTENT_ID) == len(packaging.CONTENT_ID) == 36
assert set(packaging.RUNTIME_MODULES) == {"libSceFios2.prx", "libc.prx"}
with tempfile.TemporaryDirectory() as directory:
    sdk = Path(directory) / "sdk"
    modules = sdk / "src/modules"
    modules.mkdir(parents=True)
    output = Path(directory) / "package"
    for name in packaging.RUNTIME_MODULES:
        (modules / name).write_bytes(("fixture:" + name).encode())
    packaging.stage_runtime(sdk, output)
    assert {p.name for p in (output / "sce_module").iterdir()} == set(packaging.RUNTIME_MODULES)
    for name in packaging.RUNTIME_MODULES:
        source = modules / name
        expected = source.read_bytes()
        assert (output / "sce_module" / name).read_bytes() == expected
        source.unlink()
        try:
            packaging.stage_runtime(sdk, output)
        except FileNotFoundError:
            pass
        else:
            raise AssertionError("Missing runtime module accepted: " + name)
        source.write_bytes(expected)
print("Diagnostic packaging checks passed: PSVR shell flags, icons/invalid inputs, runtime copies and missing-module failures")
