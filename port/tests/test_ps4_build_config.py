"""Assert-based OpenOrbis build checks. Requires the installed SDK and LLVM tools."""
import importlib.util
from pathlib import Path
import runpy

path = Path(__file__).resolve().parents[1] / "engine/ps4/detect.py"
spec = importlib.util.spec_from_file_location("ps4_detect", path)
detect = importlib.util.module_from_spec(spec)
spec.loader.exec_module(detect)
assert detect.get_flags()["disable_path_overrides"] is False, "The engine would refuse --main-pack and show a black screen"


class Env(dict):
    editor_build = False

    def Append(self, **kwargs):
        for key, values in kwargs.items():
            self.setdefault(key, []).extend(values)

    def Clone(self):
        return Env({key: list(value) if isinstance(value, list) else value for key, value in self.items()})

    def add_program(self, target, sources):
        self["test_sources"] = sources
        return target

    def Depends(self, target, dependencies):
        assert target and dependencies

    def File(self, name):
        return path.with_name(name)

    def Command(self, target, sources, action):
        assert target == "#bin/psvr_image_descriptor.o"
        assert Path(sources[0]).is_file() and callable(action)
        assert self["ps4_mesa_driver"] in sources
        return [target]


def environment(**changes):
    values = {name: default for name, _, default in detect.get_opts()}
    values.update(detect.get_flags())
    values.update(arch="x86_64", opengl3=False, lto="auto")
    values.update(changes)
    return Env(values)


env = environment()
detect.configure(env)
assert "--target=x86_64-pc-freebsd12-elf" in env["CCFLAGS"]
assert "-march=btver2" in env["CCFLAGS"]
assert "--gc-sections" in env["LINKFLAGS"]
assert "-U__FreeBSD__" in env["CCFLAGS"]
assert "_GNU_SOURCE" in env["CPPDEFINES"]
assert "UNIX_SOCKET_UNAVAILABLE" not in env["CPPDEFINES"]
assert {"SceNet", "SceGnmDriver", "ScePad"}.issubset(env["LIBS"])
assert "--no-rosegment" in env["LINKFLAGS"]
assert len(env["ps4_extra_objects"]) == 5
assert len(env["ps4_link_inputs"]) == 3
includes = env["CCFLAGS"]
assert includes.index(str(Path(env["orbis_compat"]) / "include")) < includes.index(str(Path(env["openorbis"]) / "include"))
assert env["lto"] == "none" and env["PROGSUFFIX"] == ".elf"
for changes in ({"ps4_app": "invalid"}, {"arch": "arm64"}, {"use_volk": False}, {"opengl3": True}, {"lto": "full"}, {"openorbis": "/nonexistent/openorbis-sdk"}, {"orbis_compat": "/nonexistent/compat"}, {"mesa_ps4": "/nonexistent/mesa"}):
    try:
        detect.configure(environment(**changes))
    except RuntimeError:
        pass
    else:
        raise AssertionError("Unsupported build configuration accepted: " + repr(changes))
assert detect.get_flags()["vulkan"] and not detect.get_flags()["opengl3"]
headless = environment(vulkan=False)
detect.configure(headless)
assert "SceGnmDriver" not in headless["LIBS"] and len(headless["ps4_link_inputs"]) == 1
headless_build = runpy.run_path(str(path.with_name("SCsub")), init_globals={"env": headless, "Import": lambda _: None})
assert all("psvr" not in str(source) for source in headless_build["program_env"]["test_sources"])
assert "display_server_ps4.cpp" not in headless_build["program_env"]["test_sources"]
env["LINKFLAGS"].extend(["-s", "-Os"])
build = runpy.run_path(str(path.with_name("SCsub")), init_globals={"env": env, "Import": lambda _: None})
link_flags = build["program_env"]["LINKFLAGS"]
assert "-s" not in link_flags and "-Os" not in link_flags and "-O2" in link_flags
assert "--gc-sections" in link_flags and "-pie" in link_flags
assert "display_server_ps4.cpp" in build["program_env"]["test_sources"]
assert "#bin/psvr_image_descriptor.o" in build["program_env"]["test_sources"]
assert "psvr/hid.cpp" not in build["program_env"]["test_sources"]
for unit in ("camera", "compositor", "hmd", "hmd_setup", "log", "move", "reproj", "tracker", "xr_interface_psvr"):
    assert "psvr/" + unit + ".cpp" in build["program_env"]["test_sources"]
assert "PS4_STANDALONE_GAME" not in build["program_env"]["CPPDEFINES"]
standalone = environment(ps4_app="opensaber")
detect.configure(standalone)
standalone_build = runpy.run_path(str(path.with_name("SCsub")), init_globals={"env": standalone, "Import": lambda _: None})
assert "PS4_STANDALONE_GAME" in standalone_build["program_env"]["CPPDEFINES"]
assert "PS4_STANDALONE_GAME" not in standalone["CPPDEFINES"]  # Does not rebuild/change engine core.
display = path.with_name("display_server_ps4.cpp").read_text()
assert display.index('setenv("ORBIS_SUBMIT_DONE", "1", 1)') < display.index("context->initialize()")
print("PS4 build configuration tests passed: target ABI, corrected SDK, static Vulkan, guards, headless fallback and FSELF symbol preservation")
