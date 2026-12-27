#!/bin/sh
# Converts Source Code Pro to the LVGL fonts in ui/fonts: 1-bit for e-paper,
# 4-bit (the `_aa` files) for colour screens.
#
#   tools/gen_fonts.sh <directory holding source-code-pro-latin-{500,600,700}-normal.woff>
#
# The .woff files ship in the @fontsource/source-code-pro npm package.
# Ranges: printable ASCII, Latin-1 (æøå, °, ·) and the ellipsis. The
# largest `_aa` sizes hold only the characters they are used for.
set -eu

fonts="$1"
out="$(dirname "$0")/../ui/fonts"

gen() {
    npx --yes lv_font_conv@1.5.3 --font "$fonts/source-code-pro-latin-$2-normal.woff" \
        -r 0x20-0x7E,0xA0-0xFF,0x2026 --size "$3" --bpp 1 --format lvgl --no-compress \
        --lv-include lvgl.h --lv-font-name "$1" -o "$out/$1.c"
}

gen scp_600_12 600 12
gen scp_700_12 700 12
gen scp_700_14 700 14
gen scp_700_18 700 18
gen scp_700_20 700 20
gen scp_700_30 700 30
gen scp_700_36 700 36

gen_aa() {
    npx --yes lv_font_conv@1.5.3 --font "$fonts/source-code-pro-latin-$1-normal.woff" \
        -r "$3" --size "$2" --bpp 4 --format lvgl --no-compress --no-kerning \
        --lv-include lvgl.h --lv-font-name "scp_$1_$2_aa" -o "$out/scp_$1_$2_aa.c"
}

text=0x20-0x7E,0xA0-0xFF,0x2026
gen_aa 500 14 "$text"
gen_aa 500 15 "$text"
gen_aa 500 32 0x43,0xB0
for size in 13 14 16 17 18 20 22; do gen_aa 600 "$size" "$text"; done
gen_aa 600 26 0x30-0x39
gen_aa 600 46 "$text"
gen_aa 600 64 0x30-0x39
gen_aa 700 15 "$text"
