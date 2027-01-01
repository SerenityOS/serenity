#!/usr/bin/env -S USE_CCACHE=false bash ../.port_include.sh

port='OpenJDK'
version='17.0.22'
workdir="jdk17u-dev-jdk-${version}-5"
useconfigure='true'
use_fresh_config_guess='true'
config_guess_paths=("make/autoconf/build-aux/autoconf-config.guess")
use_fresh_config_sub='true'
config_sub_paths=("make/autoconf/build-aux/autoconf-config.sub")
files=(
    "https://github.com/openjdk/jdk17u-dev/archive/refs/tags/jdk-${version}+5.tar.gz#b380b76582419964e47c747b48644fc20d956e6c87abb9ea610162246c111db8"
)
archs=("x86_64")
toolchains=("GNU")
depends=("fontconfig" "libffi")

configure() {
    TOOLCHAIN_ARGS=()
    WARNING_IGNORE_FLAGS='-Wno-error=switch -Wno-maybe-uninitialized'
    if [ $SERENITY_TOOLCHAIN = 'Clang' ]; then
        # We need the build CC and CXX to actually be clang when using clang to cross-compile
        #    ... for some reason.
        TOOLCHAIN_ARGS=("--with-toolchain-type=clang"
                        "BUILD_CC=clang"
                        "BUILD_CXX=clang++")
        WARNING_IGNORE_FLAGS="${WARNING_IGNORE_FLAGS} -Wno-error=bitwise-instead-of-logical"
    fi

    # Note: To use ccache with OpenJDK, pass --enable-ccache
    #     It rejects the ccache symlinks.

    run bash configure \
        AR=${AR} \
        READELF=${READELF} \
        STRIP=${STRIP} \
        CXXFILT=${CXXFILT} \
        BUILD_AR=${HOST_AR} \
        BUILD_OBJCOPY=${HOST_OBJCOPY} \
        BUILD_STRIP=${HOST_STRIP} \
        --openjdk-target=${SERENITY_ARCH}-serenity \
        --with-sysroot=${SERENITY_INSTALL_ROOT} \
        --with-jvm-variants=server \
        --enable-headless-only \
        --with-debug-level=fastdebug \
        --with-native-debug-symbols=internal \
        --with-tools-dir=${SERENITY_TOOLCHAIN_BINDIR} \
        --with-extra-cflags="${WARNING_IGNORE_FLAGS}" \
        --with-extra-cxxflags="${WARNING_IGNORE_FLAGS}" \
        "${TOOLCHAIN_ARGS[@]}"
}

build() {
    run make java.base jdk.compiler java.logging java.xml jdk.zipfs java.management java.naming java.sql jdk.unsupported java.desktop   
}

install() {
    run mkdir -p "${SERENITY_INSTALL_ROOT}/usr/local/lib/jvm/"
    run sh -c "cp ./build/serenity-* ${SERENITY_INSTALL_ROOT}/usr/local/lib/jvm/openjdk-17 -rf"
    run ln -s /usr/local/lib/jvm/openjdk-17/jdk/lib/server/libjvm.so "${SERENITY_INSTALL_ROOT}/usr/local/lib/jvm/openjdk-17/jdk/lib/"
}

post_install() {
    mkdir -p "${SERENITY_INSTALL_ROOT}/etc/fstab.d"
    echo '/usr/local/lib/jvm/openjdk-17/jdk /usr/local/lib/jvm/openjdk-17/jdk bind bind,wxallowed,axallowed' > "${SERENITY_INSTALL_ROOT}/etc/fstab.d/openjdk"
}
