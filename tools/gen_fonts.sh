#!/bin/sh
# Converts Source Code Pro to the 1-bit LVGL fonts in ui/fonts.
#
#   tools/gen_fonts.sh <directory holding source-code-pro-latin-{600,700}-normal.woff>
#
# The .woff files ship in the @fontsource/source-code-pro npm package.
# Ranges: printable ASCII, Latin-1 (æøå, °, ·) and the ellipsis.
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
