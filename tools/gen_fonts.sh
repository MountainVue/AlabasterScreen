#!/bin/sh
# Converts Source Code Pro to the antialiased LVGL fonts in ui/fonts.
#
#   tools/gen_fonts.sh <directory holding source-code-pro-latin-{500,600,700}-normal.woff>
#
# The .woff files ship in the @fontsource/source-code-pro npm package.
# Ranges: printable ASCII, Latin-1 (æøå, °, ·) and the ellipsis. The
# largest sizes hold only the characters they are used for.
set -eu

fonts="$1"
out="$(dirname "$0")/../ui/fonts"

gen() {
    npx --yes lv_font_conv@1.5.3 --font "$fonts/source-code-pro-latin-$1-normal.woff" \
        -r "$3" --size "$2" --bpp 4 --format lvgl --no-compress --no-kerning \
        --lv-include lvgl.h --lv-font-name "scp_$1_$2" -o "$out/scp_$1_$2.c"
}

text=0x20-0x7E,0xA0-0xFF,0x2026
gen 500 14 "$text"
gen 500 15 "$text"
gen 500 32 0x43,0xB0
for size in 13 14 16 17 18 20 22 32; do gen 600 "$size" "$text"; done
gen 600 26 0x30-0x39
gen 600 46 "$text"
gen 600 64 0x30-0x39
gen 600 168 0x30-0x3A
gen 700 15 "$text"
