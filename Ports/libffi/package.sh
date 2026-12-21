#!/usr/bin/env -S bash ../.port_include.sh
port='libffi'
version='3.8.3'
useconfigure='true'
files=(
    "https://github.com/libffi/libffi/releases/download/v${version}/libffi-${version}.tar.gz#ec4eced49619165c5a18a66b00a0a501250e74eb1b0e7b6547c8beabf95a98e2"
)
