#!/usr/bin/env -S bash ../.port_include.sh
port='glfw'
version='3.5.1'
useconfigure='true'
files=(
    "https://github.com/glfw/glfw/releases/download/${version}/glfw-${version}.zip#ea79bc5feffc254c87291980c2d0bce9acebb68c4983b79f961dcd2cb8a611a0"
    "https://github.com/glfw/glfw/commit/a8e21e28da2c336052f4c99e82c621d985c35d02.patch#f8eb22f2e90cab8411c91ecf49a35203479905ae7a9b69b96c9d575e4e3fc44d"
    "https://github.com/glfw/glfw/commit/1f532f8f3fb5c2c86304ac4b63528ad79bb9e3f4.patch#73ca4423ee6d1aafe22335cba33dd098335276785201888bd0badadb2cbab3eb"
    "https://github.com/glfw/glfw/commit/542bee1306cc7662df2a964862a77d0a7ca90eb5.patch#7f4022e385fc4a46fbaa2c6ec84efc923448391827c48105f99ac7cda54b74c6"
    "https://github.com/glfw/glfw/commit/5e8231a4bffd24c3f9da87292bef24d70c3b4d00.patch#fcc1de58321a1b610ef31d466de4c4d693f682a35a2609f549474b8711eec4ff"
    "https://github.com/glfw/glfw/commit/b6deacdc67016750692e28318d9863df3c742566.patch#6b6dde84bdcb36324f01fba2a3ce0015480edcf6a7173837b0d3467559c13be5"
    "https://github.com/glfw/glfw/commit/065cb103b4966cdc8b20fd1106859df942c57498.patch#9e4ba990c6f50404dcc5468e63575fbd670e575648d95c4515059f43653fec8f"
    "https://github.com/glfw/glfw/commit/ff5010b755e7aabfdf9484b52c1be62aa328ebb5.patch#0059e0f9a8245bb8348b6d34ba1ee113fff9fc59d8174dadd54f7d29b4dce9ee"
    "https://github.com/glfw/glfw/commit/9e6045b1fa63a605b7413b31d4f345730d545f35.patch#5758df7928b4aa315601f9f1202b6cc040d4d6c0fbf4f41b74b3300059af0979"
    "https://github.com/glfw/glfw/commit/f1070efb181e788187f3c8a5652c029f1ae86d8e.patch#d81fc6bbb0d4668fe478685a60fcab0e24cd00a39cb9686ff1b4e626967533c1"
    "https://github.com/glfw/glfw/commit/38943c2156d8dce810ca19f8c97be51e60295559.patch#ca7825566b1362aa765b1de1dcc56563247131ae7095c7ea407dcc2b2a367a01"
    "https://github.com/glfw/glfw/commit/c2bccfda0a24f040b7120eec64197895d196b12f.patch#d13befb8a5c4ac3be9386b6c76660668182d7d6d5a4c3c03716df2a2e96f8834"
    "https://github.com/glfw/glfw/commit/f42598e2a126c51c245905a971fabda33103985b.patch#bebe47b3a58941081231a9c155cc0362c1e7e9a6bdb9d3c18ca155afbe54c628"
    "https://github.com/glfw/glfw/commit/ad485c296e38e0f5cdb4f0b05123669fc42c76ff.patch#2d5c3640ff3a93e00b7f25d7262d72aa25d67c19aaa3b10a30693ec74fc6d5fa"
    "https://github.com/glfw/glfw/commit/a3e006b4535b1059abeab34c7be22a17f0389355.patch#7b0d7b78d008529be5ef8a57cd4f3e2eb5b798949f281f57c041dd592747bba8"
    "https://github.com/glfw/glfw/commit/c923d1be92aa50b9480a9651ba06ea4d4f2f8556.patch#4a3df74f8739a891bd45b3e329a5452f7ebf4e7881a0ac966fa3ae130ee14b4f"
    "https://github.com/glfw/glfw/commit/e9aa24f1d494f95426fa217b853c0b96b2c013f1.patch#b491bfca816454e8f27dd981c0c4144223b428f8aa0bf62d9bbdb90d90c165d2"
    "https://github.com/glfw/glfw/commit/5863b8f546796da4c4f27dd9c7c7e2d06c0633f4.patch#a9876d7263d6db53d13fa29e00488dd988b21e7f4650e89544247a7ad355d3a7"
    "https://github.com/glfw/glfw/commit/b30a503e4efbd5e37fcfbb8ca578f473dafbc631.patch#b6f800d826b9652b43872e2f26e310b01534234def3de52db226e2b054c65726"
    "https://github.com/glfw/glfw/commit/934a37bf1f9b68f39573bbf5160eef73c7af442a.patch#215c2cf1d8256566d2f2f040c2238816893349781a0c0a70487c905aa7e9adf3"
    "https://github.com/glfw/glfw/commit/1e8c9544591b684e60c4d4d8f7963124b7d637c4.patch#693adfa1b3d874b032e95c1d1e913b8c5b99c8334b01e051859224c8f312959a"
    "https://github.com/glfw/glfw/commit/a1ca6f0bc098d1b5123eb3b0055757b49c261723.patch#d6f5ffff61f07d4634e3ef25b360bee5a79e5a6baa634e93bd722338006a51fc"
    "https://github.com/glfw/glfw/commit/744c3de3658a9929bcb5378d3f373a37f046fb11.patch#9128bc07d8cb1b9a4b7fe86012a30131a663b871e41a9571dfc5b85c34f3ead8"
    "https://github.com/glfw/glfw/commit/9af719e6073a317f2dfa17f6cf0c373619b1ec8c.patch#215e4ba9b267c254da7e8bbf9eac073f2ed42b4e44a82fc473a237f7b00fa879"
)

post_fetch() {
    patches=(
        "a8e21e28da2c336052f4c99e82c621d985c35d02.patch"
        "1f532f8f3fb5c2c86304ac4b63528ad79bb9e3f4.patch"
        "542bee1306cc7662df2a964862a77d0a7ca90eb5.patch"
        "5e8231a4bffd24c3f9da87292bef24d70c3b4d00.patch"
        "b6deacdc67016750692e28318d9863df3c742566.patch"
        "065cb103b4966cdc8b20fd1106859df942c57498.patch"
        "ff5010b755e7aabfdf9484b52c1be62aa328ebb5.patch"
        "9e6045b1fa63a605b7413b31d4f345730d545f35.patch"
        "f1070efb181e788187f3c8a5652c029f1ae86d8e.patch"
        "38943c2156d8dce810ca19f8c97be51e60295559.patch"
        "c2bccfda0a24f040b7120eec64197895d196b12f.patch"
        "f42598e2a126c51c245905a971fabda33103985b.patch"
        "ad485c296e38e0f5cdb4f0b05123669fc42c76ff.patch"
        "a3e006b4535b1059abeab34c7be22a17f0389355.patch"
        "c923d1be92aa50b9480a9651ba06ea4d4f2f8556.patch"
        "e9aa24f1d494f95426fa217b853c0b96b2c013f1.patch"
        "5863b8f546796da4c4f27dd9c7c7e2d06c0633f4.patch"
        "b30a503e4efbd5e37fcfbb8ca578f473dafbc631.patch"
        "934a37bf1f9b68f39573bbf5160eef73c7af442a.patch"
        "1e8c9544591b684e60c4d4d8f7963124b7d637c4.patch"
        "a1ca6f0bc098d1b5123eb3b0055757b49c261723.patch"
        "744c3de3658a9929bcb5378d3f373a37f046fb11.patch"
        "9af719e6073a317f2dfa17f6cf0c373619b1ec8c.patch"
    )

    for patch in "${patches[@]}"; do
        if [ -f "${workdir}/.${patch}_applied" ]; then
            continue
        fi

        run patch -p1 < "${PORT_META_DIR}/${patch}"
        run touch ".${patch}_applied"
    done
}

configure() {
    cmake -S "${PORT_BUILD_DIR}/glfw-${version}" -B "${PORT_BUILD_DIR}/build" \
        -DCMAKE_TOOLCHAIN_FILE="${SERENITY_BUILD_DIR}/CMakeToolchain.txt" \
        -DBUILD_SHARED_LIBS=ON \
        -DGLFW_BUILD_EXAMPLES=OFF \
        -DGLFW_BUILD_TESTS=OFF \
        -DGLFW_BUILD_DOCS=OFF
}

build() {
    cmake --build "${PORT_BUILD_DIR}/build" --parallel "${MAKEJOBS}"
}

install() {
    cmake --install "${PORT_BUILD_DIR}/build"
}
