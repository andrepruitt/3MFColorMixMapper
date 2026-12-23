#!/bin/sh
# Limit loader overrides to this process and its children.
set -eu
root=$(CDPATH= cd -P -- "$(dirname -- "$(readlink -f -- "$0")")" && pwd)
export LD_LIBRARY_PATH="$root/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export QT_PLUGIN_PATH="$root/plugins"
export QT_QPA_PLATFORM_PLUGIN_PATH="$root/plugins/platforms"
exec "$root/bin/3MFColorMixMapper" "$@"
