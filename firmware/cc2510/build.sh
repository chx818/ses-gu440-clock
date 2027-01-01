#!/bin/sh
set -eu
FW_DIR="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$FW_DIR/../.." && pwd)"
BUILD="$ROOT/build"
mkdir -p "$BUILD"
cd "$FW_DIR"
src=clock.c
name=clock
flags=""
if [ "${1:-}" = refurbish ]; then
    name=refurbish
    src=refurbish.c
fi
if [ "${1:-}" = fast ]; then
    name=fast
    flags="-DFAST_CLOCK"
fi
if [ "${1:-}" = fast-c2 ]; then
    name=fast-c2
    flags="-DFAST_CLOCK -DFAST_C2"
fi
if [ "${1:-}" = canvas ]; then
    name=canvas
    flags="-DFAST_CLOCK -DFAST_C2 -DCANVAS"
fi
if [ "${1:-}" = canvas-js ]; then
    name=canvas-js
    flags="-DFAST_CLOCK -I. -DJS_FAST -DJS_CLEAN -DCANVAS"
fi
if [ "${1:-}" = canvas-js0c1-full ]; then
    name=canvas-js0c1-full
    flags="-DFAST_CLOCK -I. -DJS_FAST -DJS_CLEAN -DCANVAS -DJS0C1_FULL"
fi
if [ "${1:-}" = canvas-js0c1 ]; then
    name=canvas-js0c1
    flags="-DFAST_CLOCK -I. -DJS_FAST -DJS0C1_WAVE -DJS_CLEAN -DCANVAS"
fi
if [ "${1:-}" = canvas-pm1 ]; then
    name=canvas-pm1
    flags="-DFAST_CLOCK -DFAST_C2 -DCANVAS -DPM1_SLEEP"
fi
if [ "${1:-}" = canvas-nofd ]; then
    name=canvas-nofd
    flags="-DFAST_CLOCK -DFAST_C2 -DCANVAS -DNO_FD_POLL"
fi
if [ "${1:-}" = canvas-keep ]; then
    name=canvas-keep
    flags="-DFAST_CLOCK -DFAST_C2 -DCANVAS -DFIELD_KEEP_POLL"
fi
if [ "${1:-}" = auto-keep ]; then
    name=auto-keep
    flags="-DFAST_CLOCK -I. -DJS_FAST -DJS_CLEAN -DPANEL_AUTO -DCANVAS -DFIELD_KEEP_POLL"
fi
if [ "${1:-}" = canvas-js0c1-quick ]; then
    name=canvas-js0c1-quick
    flags="-DFAST_CLOCK -I. -DJS_FAST -DJS0C1_WAVE -DCANVAS"
fi
if [ "${1:-}" = auto ]; then
    name=auto
    flags="-DFAST_CLOCK -I. -DJS_FAST -DJS_CLEAN -DPANEL_AUTO -DCANVAS"
fi
if [ "${1:-}" = scan ]; then
    name=scan
    flags="-DFLASH_SCAN"
fi
if [ "${1:-}" = window ]; then
    name=window
    flags="-DWINDOW_TEST"
fi
if [ "${1:-}" = calibration ]; then
    name=calibration
    flags="-DCALIBRATION"
fi
if [ "${1:-}" = prepare ]; then
    name=prepare
    flags="-DPREPARE_GU440"
fi
if [ "${1:-}" = test ]; then
    name=replay
    (cd "$ROOT" && node tests/test.js)
    flags="-DCLOCK_TEST"
fi
# SDCC clears XSEG before main. Reserve the entire host request including nonce.
# PM2 keeps XDATA 0xF000-0xFDA1 only (0xFDA2-0xFEFF is lost). Retained
# arrays (note/active/geom/logbuf/pm2_buf/pm2_dma) are __at 0xF004-0xF30E;
# the linker XSEG at 0xF310 holds frame + work + check (2788 bytes), whose
# tail inside 0xFDA2-0xFDF3 is disposable (rebuilt before any wake use).
ram=0xf310
size=0xae4
if [ "$src" = refurbish.c ]; then ram=0xf008; size=0xe38; fi
sdcc $flags -I"$ROOT" -mmcs51 --model-small --stack-auto --opt-code-size --code-size 0x7c00 --xram-loc "$ram" --xram-size "$size" --iram-size 256 -o "$BUILD/$name.ihx" "$src"
if [ "$src" = refurbish.c ]; then
    grep -Eq '^[[:space:]]*XSEG[[:space:]]+0000[Ff]008[[:space:]]' "$BUILD/$name.map" || exit 1
fi
output="$BUILD/$name.bin"
makebin -p -s 32768 "$BUILD/$name.ihx" "$output"
tail -6 "$BUILD/$name.mem"
wc -c "$output"
