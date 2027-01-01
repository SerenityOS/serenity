#!/usr/bin/env -S bash ../.port_include.sh
port='lwjgl3'
# NOTE: This port is intentionally outdated so it can run Minecraft 1.13.2
version='3.3.6'
files=(
    "https://github.com/LWJGL/lwjgl3/archive/refs/tags/${version}.tar.gz#be7e38712236908aa7ff0bf84af034c241a0624a7387414c7ed3aa742a5a44b3"
)

depends=(
    'glfw'
    'libffi'
    'libopenal'
    'OpenJDK'
)

configopts=(
    '-Dplatform=serenity'
    '-Djavadoc.skip=true'
    '-Dbinding.assimp=false'
    '-Dbinding.bgfx=false'
    '-Dbinding.cuda=false'
    '-Dbinding.egl=false'
    '-Dbinding.fmod=false'
    '-Dbinding.freetype=false'
    '-Dbinding.harfbuzz=false'
    '-Dbinding.hwloc=false'
    '-Dbinding.jawt=false'
    '-Dbinding.ktx=false'
    '-Dbinding.libdivide=false'
    '-Dbinding.llvm=false'
    '-Dbinding.lmdb=false'
    '-Dbinding.lz4=false'
    '-Dbinding.meow=false'
    '-Dbinding.meshoptimizer=false'
    '-Dbinding.msdfgen=false'
    '-Dbinding.nanovg=false'
    '-Dbinding.nfd=false'
    '-Dbinding.nuklear=false'
    '-Dbinding.odbc=false'
    '-Dbinding.opencl=false'
    '-Dbinding.opengles=false'
    '-Dbinding.openvr=false'
    '-Dbinding.openxr=false'
    '-Dbinding.opus=false'
    '-Dbinding.par=false'
    '-Dbinding.remotery=false'
    '-Dbinding.rpmalloc=false'
    '-Dbinding.shaderc=false'
    '-Dbinding.spvc=false'
    '-Dbinding.sse=false'
    '-Dbinding.tinyexr=false'
    '-Dbinding.tinyfd=false'
    '-Dbinding.tootle=false'
    '-Dbinding.vulkan=false'
    '-Dbinding.vma=false'
    '-Dbinding.xxhash=false'
    '-Dbinding.yoga=false'
    '-Dbinding.zstd=false'
    '-Djava-only.binding.glfw=true'
    '-Djava-only.binding.jemalloc=true'
    '-Djava-only.binding.opengl=true'
    '-Djava-only.binding.openal=true'
    '-Djava-only.binding.stb=true'
    '-Djava-only.binding.core=true'
    "-Djni.headers=$HOME/Coding/serenity/Build/x86_64/Root/usr/local/lib/jvm/openjdk-17/jdk/include"
    "-Dserenity.cc=${CC}"
    "-Dserenity.strip=${STRIP}"
)

build() {
    case "$SERENITY_ARCH" in
        x86_64) LWJGL_BUILD_ARCH="x64" ;;
        aarch64) LWJGL_BUILD_ARCH="arm64" ;;
        riscv64) LWJGL_BUILD_ARCH="riscv64" ;;
        *) exit 1
    esac
    export LWJGL_BUILD_ARCH
    run ant init compile-templates generate compile compile-native release "${configopts[@]}"
}

install() {
    run mkdir -p "${SERENITY_INSTALL_ROOT}/usr/local/share/lwjgl/jar"
    run sh -c "cp bin/RELEASE/*/*.jar ${SERENITY_INSTALL_ROOT}/usr/local/share/lwjgl/jar"

    run mkdir -p "${SERENITY_INSTALL_ROOT}/usr/local/share/lwjgl/native"
    run sh -c "cp bin/libs/native/serenity/x64/org/lwjgl/*.so ${SERENITY_INSTALL_ROOT}/usr/local/share/lwjgl/native"
    run sh -c "cp bin/libs/native/serenity/x64/org/lwjgl/*/*.so ${SERENITY_INSTALL_ROOT}/usr/local/share/lwjgl/native"
}
