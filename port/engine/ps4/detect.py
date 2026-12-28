# Godot/OpenOrbis platform using the native Orbis Mesa Vulkan driver.
import os
from pathlib import Path
import shutil


def get_name():
    return "PS4 (OpenOrbis)"


def can_build():
    return shutil.which("clang++") is not None and shutil.which("ld.lld") is not None


def get_opts():
    research = Path.home() / "ps4-godot-port-research"
    return [
        ("ps4_app", "Application bootstrap: loader or opensaber", "loader"),
        ("openorbis", "OpenOrbis SDK root", os.environ.get("OO_PS4_TOOLCHAIN", str(Path.home() / "ps4-tools/OpenOrbis/PS4Toolchain"))),
        ("orbis_compat", "Built orbis-compat overlay", os.environ.get("ORBIS_COMPAT_DIR", str(research / "orbis-compat"))),
        ("mesa_ps4", "Built Orbis Mesa directory", str(research / "mesa-ps4/build-orbis")),
    ]


def get_flags():
    return {
        "arch": "x86_64",
        "target": "template_debug",
        "vulkan": True,
        "use_volk": True,
        "opengl3": False,
        "builtin_pcre2_with_jit": False,
        "module_raycast_enabled": False,
        "module_openxr_enabled": False,
        "accesskit": False,
        "sdl": False,
        # The loader starts external packs through --main-pack, which templates refuse by default.
        "disable_path_overrides": False,
    }


def configure(env):
    if env["ps4_app"] not in ("loader", "opensaber"):
        raise RuntimeError("PS4 application must be loader or opensaber")
    sdk = Path(env["openorbis"]).expanduser().resolve()
    for name in ("include/stdio.h", "include/c++/v1/vector", "lib/crt1.o", "link.x"):
        if not (sdk / name).is_file():
            raise RuntimeError("Incomplete OpenOrbis SDK: " + str(sdk / name))
    if env["arch"] != "x86_64" or env.editor_build:
        raise RuntimeError("PS4 currently builds x86_64 runtime templates only")
    if env["opengl3"]:
        raise RuntimeError("PS4 supports the native Vulkan backend, not OpenGL")
    if env["vulkan"] and not env["use_volk"]:
        raise RuntimeError("PS4 Vulkan requires the statically initialized Volk loader")
    compat = Path(env["orbis_compat"]).expanduser().resolve()
    # Keep the platform's tested TLS hook instead of the archive's fallback.
    archive = compat / "build/liborbis-compat-godot.a"
    libc16 = sorted((compat / "build/libc16").glob("*.o"))
    if not (compat / "include/bits/alltypes.h").is_file() or not archive.is_file() or len(libc16) != 5:
        raise RuntimeError("Build orbis-compat first: " + str(compat))
    env["ps4_extra_objects"] = [str(p) for p in libc16]
    env["ps4_link_inputs"] = [str(archive)]
    env.Append(LINKFLAGS=["--whole-archive", str(archive), "--no-whole-archive"])
    if env["vulkan"]:
        env.Append(CPPDEFINES=["VULKAN_ENABLED", "RD_ENABLED"])
        mesa = Path(env["mesa_ps4"]).expanduser().resolve()
        driver = mesa / "src/amd/vulkan/libvulkan_radeon.a"
        zlib = mesa / "subprojects/zlib-1.3.1/libz.a"
        if not driver.is_file() or not zlib.is_file():
            raise RuntimeError("Build the Orbis Mesa Vulkan driver and zlib first: " + str(mesa))
        env.Append(LINKFLAGS=["--whole-archive", str(driver), "--no-whole-archive", str(zlib)])
        env["ps4_link_inputs"].extend([str(driver), str(zlib)])
        env["ps4_mesa_build"] = str(mesa)
        env["ps4_mesa_driver"] = str(driver)
        env["ps4_descriptor_builder"] = str(Path(__file__).resolve().parents[1] / "build_psvr_descriptor.py")
        env.Append(LIBS=["SceGnmDriver", "SceVideoOut"])
    if env["lto"] == "auto":
        env["lto"] = "none"
    if env["lto"] != "none":
        raise RuntimeError("PS4 LTO is not validated")
    env["CC"] = shutil.which("clang")
    env["CXX"] = shutil.which("clang++")
    env["LINK"] = shutil.which("ld.lld")
    env["AR"] = shutil.which("llvm-ar")
    env["RANLIB"] = shutil.which("llvm-ranlib")
    if not all(env[x] for x in ("CC", "CXX", "LINK", "AR", "RANLIB")):
        raise RuntimeError("Clang, LLD, llvm-ar and llvm-ranlib are required")
    env.Append(CPPPATH=["#platform/ps4"])
    env.Append(CPPDEFINES=["PS4_ENABLED", "UNIX_ENABLED", "__ORBIS__", "_GNU_SOURCE", "NO_URANDOM"])
    env.Append(CCFLAGS=["--target=x86_64-pc-freebsd12-elf", "--sysroot=" + str(sdk), "-isystem", str(compat / "include"), "-isystem", str(sdk / "include"), "-U__FreeBSD__", "-march=btver2", "-fPIC", "-ffunction-sections", "-fdata-sections"])
    env.Append(CXXFLAGS=["-nostdinc++", "-isystem", str(sdk / "include/c++/v1")])
    env.Append(LINKFLAGS=["-m", "elf_x86_64", "-pie", "--sysroot=" + str(sdk), "--script=" + str(Path(__file__).with_name("link.x").resolve()), "--eh-frame-hdr", "--no-rosegment", "--gc-sections"])
    env.Append(LIBPATH=[str(sdk / "lib")])
    # crt1 is intentionally a source node, before the static libraries.
    env["ps4_crt"] = str(sdk / "lib/crt1.o")
    env.Append(LIBS=["c++", "c++abi", "m", "c", "kernel", "SceSysmodule", "SceSystemService", "SceRandom", "SceAudioOut", "SceUserService", "ScePad", "SceNet", "SceNetCtl"])
    env["PROGSUFFIX"] = ".elf"
