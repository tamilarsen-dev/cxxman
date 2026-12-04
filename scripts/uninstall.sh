#!/bin/sh
# Removes what install.sh installed (PLAN section 11.4), from $PREFIX (default
# ~/.local). The config file, if you made one, is left alone.
set -eu

prefix=${PREFIX:-"$HOME/.local"}
removed=no
if [ -f "$prefix/bin/cxxman" ]; then
    rm -f "$prefix/bin/cxxman"
    removed=yes
fi
if [ -d "$prefix/share/cxxman" ]; then
    rm -rf "$prefix/share/cxxman"
    removed=yes
fi

if [ "$removed" = yes ]; then
    echo "removed cxxman from $prefix"
else
    echo "cxxman is not installed in $prefix (set PREFIX if you installed it elsewhere)"
fi
config="${XDG_CONFIG_HOME:-$HOME/.config}/cxxman"
if [ -d "$config" ]; then
    echo "your settings in $config were kept; delete the directory to remove them"
fi
