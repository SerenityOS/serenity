#!/usr/bin/env -S bash ../.port_include.sh
port='libatomic_ops'
version='7.10.2'
useconfigure='true'
use_fresh_config_sub='true'
files=(
    "https://github.com/bdwgc/libatomic_ops/releases/download/v${version}/libatomic_ops-${version}.tar.gz#f42f07e6ebe9ae10d36ba234bfa233c9f8d46f54b0298956ee373b42baaac6e8"
)
