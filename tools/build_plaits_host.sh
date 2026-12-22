#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Build the Plaits sound engines for the LOCAL host checks.
set -eu
cd "$(dirname "$0")/.."

JOBS="${BR_DSP_JOBS:-4}"
case "$JOBS" in
    ''|*[!0-9]*|0) echo "build_plaits_host.sh: BR_DSP_JOBS must be a positive integer (got '$JOBS')" >&2; exit 2 ;;
esac

PLOUT=build/host/plaits_reference
mkdir -p "$PLOUT"
rm -f "$PLOUT"/*.o

{
    for src in \
        firmware/plaits/plaits_c_api.cc \
        firmware/plaits_kit/plaits_kit_c_api.cc \
        $(find firmware/plaits/upstream/plaits firmware/plaits/upstream/stmlib -name '*.cc' -type f | sort); do
        rel=${src#firmware/plaits/}
        case "$src" in firmware/plaits_kit/*) rel=${src#firmware/plaits_kit/} ;; esac
        echo "$src $PLOUT/plaits_$(printf '%s' "$rel" | tr '/' '_').o"
    done
} | xargs -L 1 -P "$JOBS" sh -c '
    CXX="${CXX:-c++}"
    src=$1; obj=$2
    exec "$CXX" ${PLAITS_CXXFLAGS:-} -std=c++14 -O2 -DTEST -ffp-contract=off \
        -fno-exceptions -fno-rtti -fno-threadsafe-statics \
        -Dstmlib=plaits_stmlib \
        -Ifirmware/plaits -Ifirmware/src -Ifirmware/plaits/upstream \
        -c "$src" -o "$obj"
' _
