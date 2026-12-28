#!/bin/bash
# Builds GDOT00048 from this checkout on ARM64 or x86-64 Linux. See README.md next to this file.
# These are the steps that produced 01.01, merged into one script for a clean container.
# Usage: [JOBS=n] build.sh DEMO.pck
set -euo pipefail
DEMO="$(realpath "$1")"
LOADER="$(cd "$(dirname "$0")/../.." && pwd)"
E="$LOADER/port/engine"
R=~/ps4-godot-port-research
export OO_PS4_TOOLCHAIN=~/ps4-tools/OpenOrbis/PS4Toolchain PATH=~/ps4-tools/bin:$PATH GOTOOLCHAIN=local

echo "== sources"
mkdir -p $R ~/ps4-tools/OpenOrbis ~/ps4-tools/bin ~/log; cd $R
get() { mkdir -p $2; cd $2; git init -q; git remote add origin $1 2>/dev/null || true; git fetch -q --depth 1 origin $3; git checkout -q FETCH_HEAD; cd ..; echo "ok $2"; }
get https://github.com/orbis-ports/mesa-ps4 mesa-ps4 1a59cc147b54e3970814b37313e2f27357672e9d &
get https://github.com/orbis-ports/orbis-compat orbis-compat 6922a7b6f4291a28edd239f1a4db50ed7aa00359 &
get https://github.com/orbis-ports/orbis-porting-kit orbis-porting-kit 213b0c38ff25ea7ca402c8844a6494086d0f1cae &
get https://github.com/godotengine/godot godot-4.8 6b1d9928daae3867beddb1110a99468b4b09cf34 &
(cd ~/ps4-tools; for r in create-fself create-gp4 LibOrbisPkg; do git clone -q --depth 1 https://github.com/OpenOrbis/$r && echo "ok $r"; done) &
(curl -sSL https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/releases/download/v0.5.4/toolchain-llvm-18.tar.gz | tar xz -C ~/ps4-tools/OpenOrbis && echo ok sdk) &
wait
mv ~/ps4-tools/OpenOrbis/OpenOrbis/PS4Toolchain ~/ps4-tools/OpenOrbis/

echo "== patches"
cd $R/orbis-compat && git apply $E/patches/orbis-compat-termux-host.patch
cd $R/godot-4.8 && git apply $E/patches/godot-4.8-*.patch && ln -sfn $E/ps4 platform/ps4
cd $R/mesa-ps4 && git apply $E/patches/mesa-psvr-shared-display.patch $E/patches/mesa-orbis-command-staging.patch
cp $E/mesa/psvr_display.h $E/mesa/psvr_display.inc src/vulkan/wsi/
cd ~/ps4-tools/create-fself && git apply $E/patches/create-fself-bss-boundary.patch

echo "== packaging tools"
(cd cmd/create-fself && go build -modfile=go-linux.mod -o ~/ps4-tools/bin/create-fself .)
(cd ~/ps4-tools/create-gp4/cmd/create-gp4 && go build -o ~/ps4-tools/bin/create-gp4 .)
dotnet publish ~/ps4-tools/LibOrbisPkg/PkgTool.Core/PkgTool.Core.csproj -c Release -o ~/ps4-tools/pkgtool -v q --nologo

echo "== orbis-compat"
cd $R/orbis-compat && ./build.sh
cp build/liborbis-compat.a build/liborbis-compat-godot.a
llvm-ar d build/liborbis-compat-godot.a orbis_thread_atexit.o

echo "== Mesa"
C=$R/mesa-cross; mkdir -p $C/lib/pkgconfig
sed -e "s#@ORBIS_CC@#/usr/local/bin/clang#g; s#@ORBIS_CXX@#/usr/local/bin/clang++#g; s#@ORBIS_AR@#/usr/local/bin/llvm-ar#g; s#@ORBIS_STRIP@#/usr/local/bin/llvm-strip#g; s#@OO_PS4_TOOLCHAIN@#$OO_PS4_TOOLCHAIN#g; s#@ORBIS_COMPAT@#$R/orbis-compat#g; s#@ORBIS_KIT@#$R/orbis-porting-kit#g; s#@ORBIS_CROSS@#$C#g" $R/orbis-porting-kit/cmake/orbis.ini.in > $C/orbis.ini
cd $R/mesa-ps4; rm -rf build-orbis
meson setup build-orbis --cross-file $C/orbis.ini -Dplatforms=orbis -Dvulkan-drivers=amd -Dgallium-drivers= \
 -Dopengl=false -Dgles1=disabled -Dgles2=disabled -Degl=disabled -Dglx=disabled -Dgbm=disabled -Dglvnd=disabled \
 -Dvideo-codecs= -Dllvm=disabled -Dxmlconfig=disabled -Dbuildtype=release \
 -Dzlib=enabled -Dshader-cache=enabled -Dforce_fallback_for=zlib -Dradv-build-id=$( (git rev-parse HEAD; git diff HEAD) | sha256sum | cut -c1-40) \
 -Ddefault_library=static -Dzstd=disabled -Dvalgrind=disabled -Dlmsensors=disabled -Dlibunwind=disabled >~/log/mesa-setup.log 2>&1 || { tail -30 ~/log/mesa-setup.log; exit 1; }
tail -5 ~/log/mesa-setup.log; grep -cE ': NO' ~/log/mesa-setup.log
ninja -C build-orbis -j"${JOBS:-$(nproc)}" src/amd/vulkan/libvulkan_radeon.a subprojects/zlib-1.3.1/libz.a

echo "== Godot"
cd $R/godot-4.8
scons platform=ps4 ps4_app=loader target=template_debug debug_symbols=no optimize=size lto=none -j"${JOBS:-$(nproc)}"

echo "== package"
O=$R/native-output; mkdir -p $O; cd $O
create-fself -in=$R/godot-4.8/bin/godot.ps4.template_debug.x86_64.elf -out=$O/godot.oelf --eboot $O/eboot.bin --paid 0x3800000000000011 --sdkver 0x05508001
python3 $E/package_diagnostic.py --flat --demo-pck "$DEMO"
