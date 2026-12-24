#!/usr/bin/env -S bash ../.port_include.sh
port='jemalloc'
version='5.4.0'
useconfigure='true'
files=(
	"https://github.com/jemalloc/jemalloc/releases/download/${version}/jemalloc-${version}.tar.bz2#200776fac271093e7c2f21edd6d62657ecd2be578d9328633f2a86bfa6ef4f1d"
)
