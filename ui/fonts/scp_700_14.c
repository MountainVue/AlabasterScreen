/*******************************************************************************
 * Size: 14 px
 * Bpp: 1
 * Opts: --font ../Alabaster/node_modules/@fontsource/source-code-pro/files/source-code-pro-latin-700-normal.woff -r 0x20-0x7E,0xA0-0xFF,0x2026 --size 14 --bpp 1 --format lvgl --no-compress --lv-include lvgl.h --lv-font-name scp_700_14 -o ui/fonts/scp_700_14.c
 ******************************************************************************/

#ifdef LV_LVGL_H_INCLUDE_SIMPLE
#include "lvgl.h"
#else
#include "lvgl.h"
#endif

#ifndef SCP_700_14
#define SCP_700_14 1
#endif

#if SCP_700_14

/*-----------------
 *    BITMAPS
 *----------------*/

/*Store the image of the glyphs*/
static LV_ATTRIBUTE_LARGE_CONST const uint8_t glyph_bitmap[] = {
    /* U+0020 " " */
    0x0,

    /* U+0021 "!" */
    0xdb, 0x6c, 0x3f, 0xe0,

    /* U+0022 "\"" */
    0xcf, 0x3c, 0xf3, 0xcc,

    /* U+0023 "#" */
    0x29, 0xaf, 0xd2, 0x4b, 0xf5, 0x94, 0x50,

    /* U+0024 "$" */
    0x18, 0x31, 0xfb, 0x7, 0xf, 0x8f, 0x87, 0x47,
    0xf8, 0x60, 0xc0,

    /* U+0025 "%" */
    0x62, 0xf3, 0xf4, 0x60, 0xe, 0x5b, 0x5b, 0x9b,
    0xe,

    /* U+0026 "&" */
    0x38, 0x36, 0x1b, 0xf, 0x7, 0x17, 0xdb, 0x7d,
    0x9e, 0x7f, 0x0,

    /* U+0027 "'" */
    0xff, 0xc0,

    /* U+0028 "(" */
    0x13, 0x6c, 0xcc, 0xcc, 0xc6, 0x63,

    /* U+0029 ")" */
    0x8c, 0x63, 0x33, 0x33, 0x36, 0x6c,

    /* U+002A "*" */
    0x18, 0x18, 0xff, 0x3c, 0x3c, 0x66, 0x0,

    /* U+002B "+" */
    0x30, 0xcf, 0xcc, 0x30, 0xc0,

    /* U+002C "," */
    0xee, 0xf2, 0x6c,

    /* U+002D "-" */
    0xfc,

    /* U+002E "." */
    0xff, 0x80,

    /* U+002F "/" */
    0xc, 0x30, 0x86, 0x18, 0x43, 0xc, 0x21, 0x86,
    0x10, 0xc0,

    /* U+0030 "0" */
    0x38, 0xdb, 0x1e, 0x3f, 0x78, 0xf1, 0xb6, 0x38,

    /* U+0031 "1" */
    0x33, 0xc3, 0xc, 0x30, 0xc3, 0xc, 0xfc,

    /* U+0032 "2" */
    0x79, 0x98, 0x30, 0x61, 0xc3, 0xc, 0x30, 0xfe,

    /* U+0033 "3" */
    0x7c, 0x8c, 0x18, 0x73, 0x80, 0xc1, 0xa3, 0x7c,

    /* U+0034 "4" */
    0x1c, 0x38, 0xf3, 0x66, 0xd9, 0xbf, 0x86, 0xc,

    /* U+0035 "5" */
    0x7e, 0xc1, 0x83, 0xe0, 0xe0, 0xc1, 0xa7, 0x78,

    /* U+0036 "6" */
    0x3c, 0xcb, 0x6, 0xf, 0xd8, 0xf1, 0xb3, 0x3c,

    /* U+0037 "7" */
    0xfe, 0x18, 0x30, 0xc1, 0x86, 0xc, 0x18, 0x30,

    /* U+0038 "8" */
    0x7b, 0x3c, 0xff, 0x3b, 0x7c, 0xf3, 0x78,

    /* U+0039 "9" */
    0x79, 0x9b, 0x1e, 0x37, 0xe0, 0xc1, 0xa6, 0x78,

    /* U+003A ":" */
    0xff, 0x81, 0xff,

    /* U+003B ";" */
    0xff, 0x8d, 0xf9, 0x58,

    /* U+003C "<" */
    0x4, 0x33, 0xb8, 0xc1, 0x83, 0x83, 0x4,

    /* U+003D "=" */
    0xfc, 0x0, 0x3f,

    /* U+003E ">" */
    0x3, 0x7, 0xe, 0xc, 0xee, 0x30, 0x0,

    /* U+003F "?" */
    0xf0, 0xc6, 0x66, 0x1, 0xce, 0x70,

    /* U+0040 "@" */
    0x3e, 0x63, 0x63, 0xcf, 0xfb, 0xf3, 0xdf, 0xc0,
    0x60, 0x62, 0x1e,

    /* U+0041 "A" */
    0x1c, 0x3c, 0x3c, 0x36, 0x36, 0x66, 0x7e, 0x63,
    0xc3,

    /* U+0042 "B" */
    0xf9, 0x9b, 0x36, 0x6f, 0x98, 0xf1, 0xe3, 0xfc,

    /* U+0043 "C" */
    0x3e, 0xc3, 0x6, 0xc, 0x18, 0x30, 0x30, 0x3e,

    /* U+0044 "D" */
    0xf9, 0x9b, 0x1e, 0x3c, 0x78, 0xf1, 0xe6, 0xf8,

    /* U+0045 "E" */
    0xff, 0xc, 0x30, 0xff, 0xc, 0x30, 0xfc,

    /* U+0046 "F" */
    0xff, 0xc, 0x30, 0xff, 0xc, 0x30, 0xc0,

    /* U+0047 "G" */
    0x3e, 0xcb, 0x6, 0xc, 0xf8, 0xf1, 0xb3, 0x3e,

    /* U+0048 "H" */
    0xc7, 0x8f, 0x1e, 0x3f, 0xf8, 0xf1, 0xe3, 0xc6,

    /* U+0049 "I" */
    0xfc, 0xc3, 0xc, 0x30, 0xc3, 0xc, 0xfc,

    /* U+004A "J" */
    0xfc, 0x30, 0xc3, 0xc, 0x30, 0xf3, 0xf8,

    /* U+004B "K" */
    0xcf, 0x9b, 0x67, 0x8f, 0x9f, 0x33, 0x66, 0xc6,

    /* U+004C "L" */
    0xc3, 0xc, 0x30, 0xc3, 0xc, 0x30, 0xfc,

    /* U+004D "M" */
    0xef, 0xdf, 0xbf, 0x7f, 0xfa, 0xf5, 0xe3, 0xc6,

    /* U+004E "N" */
    0xc7, 0xcf, 0x9f, 0xbd, 0x7b, 0xf3, 0xe7, 0xc6,

    /* U+004F "O" */
    0x38, 0xdb, 0x1e, 0x3c, 0x78, 0xf1, 0xb6, 0x38,

    /* U+0050 "P" */
    0xfd, 0x8f, 0x1e, 0x3c, 0xff, 0x30, 0x60, 0xc0,

    /* U+0051 "Q" */
    0x38, 0xdb, 0x1e, 0x3c, 0x78, 0xf1, 0xf7, 0x7c,
    0x70, 0x60, 0x70,

    /* U+0052 "R" */
    0xfd, 0x8f, 0x1e, 0x3f, 0xdb, 0xb3, 0x67, 0xc6,

    /* U+0053 "S" */
    0x7d, 0x8b, 0x87, 0xc7, 0xc7, 0xc1, 0xe3, 0xf8,

    /* U+0054 "T" */
    0xff, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18,
    0x18,

    /* U+0055 "U" */
    0xc7, 0x8f, 0x1e, 0x3c, 0x78, 0xf1, 0xe3, 0x7c,

    /* U+0056 "V" */
    0xe3, 0x63, 0x66, 0x66, 0x36, 0x36, 0x3c, 0x1c,
    0x1c,

    /* U+0057 "W" */
    0xc3, 0xc3, 0xdb, 0xdb, 0xdb, 0xfa, 0x7e, 0x6e,
    0x66,

    /* U+0058 "X" */
    0x63, 0x76, 0x36, 0x3c, 0x1c, 0x3c, 0x36, 0x66,
    0x63,

    /* U+0059 "Y" */
    0xc3, 0x66, 0x66, 0x3c, 0x3c, 0x18, 0x18, 0x18,
    0x18,

    /* U+005A "Z" */
    0x7e, 0x1c, 0x30, 0xc3, 0x86, 0x1c, 0x70, 0xfe,

    /* U+005B "[" */
    0xfe, 0x31, 0x8c, 0x63, 0x18, 0xc6, 0x31, 0xf0,

    /* U+005C "\\" */
    0xc1, 0x6, 0x18, 0x20, 0xc3, 0x4, 0x18, 0x60,
    0x83, 0xc,

    /* U+005D "]" */
    0xf8, 0xc6, 0x31, 0x8c, 0x63, 0x18, 0xc7, 0xf0,

    /* U+005E "^" */
    0x30, 0xc3, 0x9a, 0x4f, 0x30,

    /* U+005F "_" */
    0xfe,

    /* U+0060 "`" */
    0xdd, 0x80,

    /* U+0061 "a" */
    0x7c, 0x8c, 0x19, 0xf6, 0x68, 0xdf, 0x80,

    /* U+0062 "b" */
    0xc1, 0x83, 0x7, 0xec, 0x78, 0xf1, 0xe3, 0xcd,
    0xf0,

    /* U+0063 "c" */
    0x3c, 0xcb, 0x6, 0xc, 0xc, 0x8f, 0x0,

    /* U+0064 "d" */
    0x6, 0xc, 0x19, 0xf6, 0x78, 0xf1, 0xe3, 0xe6,
    0xfc,

    /* U+0065 "e" */
    0x3c, 0xcf, 0x1f, 0xfc, 0xc, 0xf, 0x80,

    /* U+0066 "f" */
    0x1e, 0x60, 0xc7, 0xe3, 0x6, 0xc, 0x18, 0x30,
    0x60,

    /* U+0067 "g" */
    0x3f, 0x66, 0x66, 0x66, 0x3c, 0x60, 0x7e, 0x63,
    0x63, 0x7c,

    /* U+0068 "h" */
    0xc1, 0x83, 0x7, 0xec, 0x78, 0xf1, 0xe3, 0xc7,
    0x8c,

    /* U+0069 "i" */
    0x1c, 0x0, 0x0, 0xf8, 0x61, 0x86, 0x18, 0x61,
    0x80,

    /* U+006A "j" */
    0x1c, 0x0, 0x0, 0xf8, 0x61, 0x86, 0x18, 0x61,
    0x86, 0x1b, 0xc0,

    /* U+006B "k" */
    0xc1, 0x83, 0x6, 0x6d, 0x9f, 0x3e, 0x7c, 0xcd,
    0x8c,

    /* U+006C "l" */
    0xf0, 0x60, 0xc1, 0x83, 0x6, 0xc, 0x18, 0x30,
    0x3c,

    /* U+006D "m" */
    0xff, 0xdb, 0xdb, 0xdb, 0xdb, 0xdb, 0xdb,

    /* U+006E "n" */
    0xfd, 0x8f, 0x1e, 0x3c, 0x78, 0xf1, 0x80,

    /* U+006F "o" */
    0x38, 0xdb, 0x1e, 0x3c, 0x6d, 0x8e, 0x0,

    /* U+0070 "p" */
    0xfd, 0x8f, 0x1e, 0x3c, 0x79, 0xbe, 0x60, 0xc1,
    0x80,

    /* U+0071 "q" */
    0x3e, 0xcf, 0x1e, 0x3c, 0x7c, 0xdf, 0x83, 0x6,
    0xc,

    /* U+0072 "r" */
    0xff, 0x8c, 0x30, 0xc3, 0xc, 0x0,

    /* U+0073 "s" */
    0x7d, 0x8b, 0xc7, 0xe3, 0xd1, 0xbe, 0x0,

    /* U+0074 "t" */
    0x30, 0x63, 0xf9, 0x83, 0x6, 0xc, 0x18, 0x1e,

    /* U+0075 "u" */
    0xcf, 0x3c, 0xf3, 0xcf, 0x37, 0xc0,

    /* U+0076 "v" */
    0x63, 0x66, 0x66, 0x36, 0x34, 0x3c, 0x1c,

    /* U+0077 "w" */
    0xc3, 0xdb, 0x5b, 0x7f, 0x7f, 0x77, 0x76,

    /* U+0078 "x" */
    0xcc, 0xd9, 0xe1, 0xc7, 0x9d, 0xb3, 0x80,

    /* U+0079 "y" */
    0x63, 0x62, 0x66, 0x36, 0x34, 0x1c, 0x1c, 0x18,
    0x18, 0x70,

    /* U+007A "z" */
    0xfc, 0x63, 0x8c, 0x63, 0x8f, 0xc0,

    /* U+007B "{" */
    0x1c, 0xc3, 0xc, 0x33, 0x3, 0xc, 0x30, 0xc3,
    0x7,

    /* U+007C "|" */
    0xff, 0xff, 0xff, 0xf0,

    /* U+007D "}" */
    0xe0, 0xc3, 0xc, 0x30, 0x33, 0xc, 0x30, 0xc3,
    0x38,

    /* U+007E "~" */
    0x67, 0x38,

    /* U+00A0 " " */
    0x0,

    /* U+00A1 "¡" */
    0xff, 0x81, 0xb6, 0xd8,

    /* U+00A2 "¢" */
    0x10, 0xe7, 0xb4, 0xd3, 0x47, 0x8e, 0x10,

    /* U+00A3 "£" */
    0x3e, 0xc9, 0x83, 0xf, 0x86, 0xc, 0x30, 0xfe,

    /* U+00A4 "¤" */
    0x42, 0x7e, 0x66, 0x66, 0x66, 0x7e, 0x42,

    /* U+00A5 "¥" */
    0x66, 0x66, 0x34, 0x3c, 0x7e, 0x18, 0x7e, 0x18,
    0x18,

    /* U+00A6 "¦" */
    0xff, 0xf0, 0xff, 0xf0,

    /* U+00A7 "§" */
    0x3c, 0xc1, 0xc7, 0xec, 0xfc, 0xdf, 0x8e, 0x4c,
    0xf0,

    /* U+00A8 "¨" */
    0xd8,

    /* U+00A9 "©" */
    0x3c, 0x42, 0xbd, 0xe1, 0xe1, 0xe1, 0xbd, 0x42,
    0x3c,

    /* U+00AA "ª" */
    0xf0, 0x9f, 0x3f, 0x80,

    /* U+00AB "«" */
    0x0, 0xcf, 0x34, 0xcd, 0xcc, 0x80, 0x0,

    /* U+00AC "¬" */
    0xfe, 0xc, 0x18, 0x30,

    /* U+00AD "­" */
    0xfc,

    /* U+00AE "®" */
    0x7b, 0x3b, 0x6d, 0xfd, 0xe0,

    /* U+00AF "¯" */
    0xf0,

    /* U+00B0 "°" */
    0x69, 0x96,

    /* U+00B1 "±" */
    0x30, 0xcf, 0xcc, 0x30, 0xf, 0xc0,

    /* U+00B2 "²" */
    0xfb, 0x13, 0x6f,

    /* U+00B3 "³" */
    0xeb, 0x36, 0x9f,

    /* U+00B4 "´" */
    0x26, 0xc0,

    /* U+00B5 "µ" */
    0xcd, 0x9b, 0x36, 0x6c, 0xd9, 0xbf, 0xe0, 0xc1,
    0x80,

    /* U+00B6 "¶" */
    0x77, 0xef, 0xdf, 0xbf, 0x6e, 0xc1, 0x83, 0x6,
    0xc,

    /* U+00B7 "·" */
    0xff, 0x80,

    /* U+00B8 "¸" */
    0x49, 0xe0,

    /* U+00B9 "¹" */
    0x67, 0x18, 0xc6, 0x7c,

    /* U+00BA "º" */
    0x6b, 0x9b, 0x60,

    /* U+00BB "»" */
    0x81, 0x91, 0xbb, 0x36, 0xf9, 0x20, 0x0,

    /* U+00BC "¼" */
    0x71, 0x19, 0x8d, 0x86, 0x0, 0x40, 0xa1, 0x9d,
    0x9f, 0x3, 0x0,

    /* U+00BD "½" */
    0x71, 0x33, 0x36, 0x30, 0x0, 0x7, 0x31, 0x62,
    0x47,

    /* U+00BE "¾" */
    0xe1, 0x11, 0x99, 0x84, 0x8e, 0x1, 0x21, 0xad,
    0x9f, 0x3, 0x0,

    /* U+00BF "¿" */
    0x73, 0x9c, 0x3, 0x33, 0x98, 0xc3, 0xc0,

    /* U+00C0 "À" */
    0x10, 0x1c, 0x0, 0x1c, 0x3c, 0x3c, 0x36, 0x36,
    0x66, 0x7e, 0x63, 0xc3,

    /* U+00C1 "Á" */
    0xc, 0x18, 0x0, 0x1c, 0x3c, 0x3c, 0x36, 0x36,
    0x66, 0x7e, 0x63, 0xc3,

    /* U+00C2 "Â" */
    0x18, 0x3c, 0x0, 0x1c, 0x3c, 0x3c, 0x36, 0x36,
    0x66, 0x7e, 0x63, 0xc3,

    /* U+00C3 "Ã" */
    0x74, 0xb8, 0x1, 0xc3, 0x85, 0x1b, 0x36, 0x6d,
    0xff, 0x1e, 0x30,

    /* U+00C4 "Ä" */
    0x36, 0x0, 0x7, 0x3, 0x81, 0x41, 0xb0, 0xd8,
    0x6c, 0x7f, 0x31, 0x98, 0xc0,

    /* U+00C5 "Å" */
    0x38, 0x70, 0x1, 0xc3, 0x85, 0x1b, 0x36, 0x6d,
    0xff, 0x1e, 0x30,

    /* U+00C6 "Æ" */
    0x3f, 0x3c, 0x3c, 0x6c, 0x6f, 0x6c, 0xfc, 0xcc,
    0xcf,

    /* U+00C7 "Ç" */
    0x3e, 0xc3, 0x6, 0xc, 0x18, 0x38, 0xbf, 0x18,
    0x30, 0x31, 0xc0,

    /* U+00C8 "È" */
    0x20, 0xe0, 0x3f, 0xc3, 0xc, 0x3f, 0xc3, 0xc,
    0x3f,

    /* U+00C9 "É" */
    0x18, 0xc0, 0x3f, 0xc3, 0xc, 0x3f, 0xc3, 0xc,
    0x3f,

    /* U+00CA "Ê" */
    0x31, 0xe0, 0x3f, 0xc3, 0xc, 0x3f, 0xc3, 0xc,
    0x3f,

    /* U+00CB "Ë" */
    0x6c, 0xf, 0xf0, 0xc3, 0xf, 0xb0, 0xc3, 0xf,
    0xc0,

    /* U+00CC "Ì" */
    0x60, 0xc1, 0x3f, 0x30, 0xc3, 0xc, 0x30, 0xc3,
    0x3f,

    /* U+00CD "Í" */
    0x18, 0xc2, 0x3f, 0x30, 0xc3, 0xc, 0x30, 0xc3,
    0x3f,

    /* U+00CE "Î" */
    0x31, 0xe4, 0xbf, 0x30, 0xc3, 0xc, 0x30, 0xc3,
    0x3f,

    /* U+00CF "Ï" */
    0x6c, 0xf, 0xcc, 0x30, 0xc3, 0xc, 0x30, 0xcf,
    0xc0,

    /* U+00D0 "Ð" */
    0x7c, 0x66, 0x63, 0x63, 0xfb, 0x63, 0x63, 0x66,
    0x7c,

    /* U+00D1 "Ñ" */
    0x74, 0xb8, 0x6, 0x3e, 0x7c, 0xfd, 0xeb, 0xdf,
    0x9f, 0x3e, 0x30,

    /* U+00D2 "Ò" */
    0x20, 0x70, 0x1, 0xc6, 0xd8, 0xf1, 0xe3, 0xc7,
    0x8d, 0xb1, 0xc0,

    /* U+00D3 "Ó" */
    0x8, 0x70, 0x1, 0xc6, 0xd8, 0xf1, 0xe3, 0xc7,
    0x8d, 0xb1, 0xc0,

    /* U+00D4 "Ô" */
    0x38, 0x50, 0x1, 0xc6, 0xd8, 0xf1, 0xe3, 0xc7,
    0x8d, 0xb1, 0xc0,

    /* U+00D5 "Õ" */
    0x74, 0xb8, 0x1, 0xc6, 0xd8, 0xf1, 0xe3, 0xc7,
    0x8d, 0xb1, 0xc0,

    /* U+00D6 "Ö" */
    0x6c, 0x0, 0xe3, 0x6c, 0x78, 0xf1, 0xe3, 0xc6,
    0xd8, 0xe0,

    /* U+00D7 "×" */
    0x3, 0x37, 0x8c, 0x7b, 0x30,

    /* U+00D8 "Ø" */
    0x3a, 0xdf, 0x3e, 0xff, 0x7e, 0xf9, 0xf6, 0xf8,

    /* U+00D9 "Ù" */
    0x30, 0x70, 0x6, 0x3c, 0x78, 0xf1, 0xe3, 0xc7,
    0x8f, 0x1b, 0xe0,

    /* U+00DA "Ú" */
    0x18, 0x70, 0x6, 0x3c, 0x78, 0xf1, 0xe3, 0xc7,
    0x8f, 0x1b, 0xe0,

    /* U+00DB "Û" */
    0x38, 0xd8, 0x6, 0x3c, 0x78, 0xf1, 0xe3, 0xc7,
    0x8f, 0x1b, 0xe0,

    /* U+00DC "Ü" */
    0x6c, 0x3, 0x1e, 0x3c, 0x78, 0xf1, 0xe3, 0xc7,
    0x8d, 0xf0,

    /* U+00DD "Ý" */
    0xc, 0x18, 0x10, 0xc3, 0x66, 0x66, 0x3c, 0x3c,
    0x18, 0x18, 0x18, 0x18,

    /* U+00DE "Þ" */
    0xc1, 0x83, 0xf6, 0x3c, 0x78, 0xff, 0x60, 0xc0,

    /* U+00DF "ß" */
    0x79, 0x9b, 0x36, 0x6d, 0x9b, 0xb3, 0xe3, 0xc7,
    0xb8,

    /* U+00E0 "à" */
    0x30, 0x60, 0x60, 0x7, 0xc8, 0xc1, 0x9f, 0x66,
    0x8d, 0xf8,

    /* U+00E1 "á" */
    0xc, 0x18, 0x60, 0x7, 0xc8, 0xc1, 0x9f, 0x66,
    0x8d, 0xf8,

    /* U+00E2 "â" */
    0x18, 0x78, 0x98, 0x7, 0xc8, 0xc1, 0x9f, 0x66,
    0x8d, 0xf8,

    /* U+00E3 "ã" */
    0x36, 0x5d, 0xb0, 0x7, 0xc8, 0xc1, 0x9f, 0x66,
    0x8d, 0xf8,

    /* U+00E4 "ä" */
    0x6c, 0x0, 0x0, 0x7, 0xc9, 0xc1, 0xbf, 0xe7,
    0x8d, 0xf8,

    /* U+00E5 "å" */
    0x18, 0x68, 0x60, 0x7, 0xc8, 0xc1, 0x9f, 0x66,
    0x8d, 0xf8,

    /* U+00E6 "æ" */
    0xfe, 0x1b, 0x1b, 0x7f, 0xd8, 0xd8, 0x7f,

    /* U+00E7 "ç" */
    0x3c, 0xcb, 0x6, 0xe, 0x4f, 0x8e, 0x8, 0x18,
    0x70,

    /* U+00E8 "è" */
    0x20, 0x60, 0x60, 0x3, 0xcc, 0xf1, 0xff, 0xc0,
    0xc0, 0xf8,

    /* U+00E9 "é" */
    0xc, 0x38, 0x40, 0x3, 0xcc, 0xf1, 0xff, 0xc0,
    0xc0, 0xf8,

    /* U+00EA "ê" */
    0x18, 0x79, 0x90, 0x3, 0xcc, 0xf1, 0xff, 0xc0,
    0xc0, 0xf8,

    /* U+00EB "ë" */
    0x6c, 0x0, 0x0, 0x3, 0xcd, 0xf1, 0xff, 0xc0,
    0xc8, 0xf8,

    /* U+00EC "ì" */
    0x31, 0x86, 0xf, 0x8c, 0x63, 0x18, 0xc6,

    /* U+00ED "í" */
    0xc, 0x71, 0x80, 0xf8, 0x61, 0x86, 0x18, 0x61,
    0x80,

    /* U+00EE "î" */
    0x18, 0xf6, 0x40, 0xf8, 0x61, 0x86, 0x18, 0x61,
    0x80,

    /* U+00EF "ï" */
    0x6c, 0x0, 0x0, 0xf8, 0x61, 0x86, 0x18, 0x61,
    0x80,

    /* U+00F0 "ð" */
    0x24, 0x78, 0xf2, 0x67, 0xf8, 0xf1, 0xe3, 0xcc,
    0xf0,

    /* U+00F1 "ñ" */
    0x76, 0xa9, 0x30, 0xf, 0xd8, 0xf1, 0xe3, 0xc7,
    0x8f, 0x18,

    /* U+00F2 "ò" */
    0x20, 0xe0, 0x40, 0x3, 0x8d, 0xb1, 0xe3, 0xc6,
    0xd8, 0xe0,

    /* U+00F3 "ó" */
    0x8, 0x38, 0x40, 0x3, 0x8d, 0xb1, 0xe3, 0xc6,
    0xd8, 0xe0,

    /* U+00F4 "ô" */
    0x38, 0x71, 0xb0, 0x3, 0x8d, 0xb1, 0xe3, 0xc6,
    0xd8, 0xe0,

    /* U+00F5 "õ" */
    0x64, 0xa9, 0x20, 0x3, 0x8d, 0xb1, 0xe3, 0xc6,
    0xd8, 0xe0,

    /* U+00F6 "ö" */
    0x6c, 0x0, 0x0, 0x3, 0x8d, 0xb1, 0xe3, 0xc6,
    0xd8, 0xe0,

    /* U+00F7 "÷" */
    0x30, 0x0, 0x3f, 0x0, 0x3, 0x0,

    /* U+00F8 "ø" */
    0x3e, 0x9f, 0x7f, 0xbe, 0x7d, 0xbe, 0x0,

    /* U+00F9 "ù" */
    0x61, 0xc3, 0x0, 0xcf, 0x3c, 0xf3, 0xcf, 0x37,
    0xc0,

    /* U+00FA "ú" */
    0x18, 0x63, 0x0, 0xcf, 0x3c, 0xf3, 0xcf, 0x37,
    0xc0,

    /* U+00FB "û" */
    0x31, 0xe4, 0x80, 0xcf, 0x3c, 0xf3, 0xcf, 0x37,
    0xc0,

    /* U+00FC "ü" */
    0x6c, 0x0, 0x0, 0xcf, 0x3c, 0xf3, 0xcf, 0x37,
    0xc0,

    /* U+00FD "ý" */
    0x4, 0xc, 0x8, 0x0, 0x63, 0x62, 0x66, 0x36,
    0x34, 0x1c, 0x1c, 0x18, 0x18, 0x70,

    /* U+00FE "þ" */
    0xc1, 0x83, 0x7, 0xec, 0x78, 0xf1, 0xe3, 0xcd,
    0xf3, 0x6, 0xc, 0x0,

    /* U+00FF "ÿ" */
    0x6c, 0x0, 0x0, 0xc, 0x78, 0x9b, 0x36, 0x68,
    0x50, 0xe0, 0x83, 0x1c, 0x0,

    /* U+2026 "…" */
    0xdb
};


/*---------------------
 *  GLYPH DESCRIPTION
 *--------------------*/

static const lv_font_fmt_txt_glyph_dsc_t glyph_dsc[] = {
    {.bitmap_index = 0, .adv_w = 0, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0} /* id = 0 reserved */,
    {.bitmap_index = 0, .adv_w = 134, .box_w = 1, .box_h = 1, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1, .adv_w = 134, .box_w = 3, .box_h = 9, .ofs_x = 3, .ofs_y = 0},
    {.bitmap_index = 5, .adv_w = 134, .box_w = 6, .box_h = 5, .ofs_x = 1, .ofs_y = 5},
    {.bitmap_index = 9, .adv_w = 134, .box_w = 6, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 16, .adv_w = 134, .box_w = 7, .box_h = 12, .ofs_x = 1, .ofs_y = -2},
    {.bitmap_index = 27, .adv_w = 134, .box_w = 8, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 36, .adv_w = 134, .box_w = 9, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 47, .adv_w = 134, .box_w = 2, .box_h = 5, .ofs_x = 3, .ofs_y = 5},
    {.bitmap_index = 49, .adv_w = 134, .box_w = 4, .box_h = 12, .ofs_x = 3, .ofs_y = -2},
    {.bitmap_index = 55, .adv_w = 134, .box_w = 4, .box_h = 12, .ofs_x = 2, .ofs_y = -2},
    {.bitmap_index = 61, .adv_w = 134, .box_w = 8, .box_h = 7, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 68, .adv_w = 134, .box_w = 6, .box_h = 6, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 73, .adv_w = 134, .box_w = 4, .box_h = 6, .ofs_x = 3, .ofs_y = -3},
    {.bitmap_index = 76, .adv_w = 134, .box_w = 6, .box_h = 1, .ofs_x = 1, .ofs_y = 4},
    {.bitmap_index = 77, .adv_w = 134, .box_w = 3, .box_h = 3, .ofs_x = 3, .ofs_y = 0},
    {.bitmap_index = 79, .adv_w = 134, .box_w = 6, .box_h = 13, .ofs_x = 1, .ofs_y = -3},
    {.bitmap_index = 89, .adv_w = 134, .box_w = 7, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 97, .adv_w = 134, .box_w = 6, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 104, .adv_w = 134, .box_w = 7, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 112, .adv_w = 134, .box_w = 7, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 120, .adv_w = 134, .box_w = 7, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 128, .adv_w = 134, .box_w = 7, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 136, .adv_w = 134, .box_w = 7, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 144, .adv_w = 134, .box_w = 7, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 152, .adv_w = 134, .box_w = 6, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 159, .adv_w = 134, .box_w = 7, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 167, .adv_w = 134, .box_w = 3, .box_h = 8, .ofs_x = 3, .ofs_y = 0},
    {.bitmap_index = 170, .adv_w = 134, .box_w = 3, .box_h = 10, .ofs_x = 3, .ofs_y = -3},
    {.bitmap_index = 174, .adv_w = 134, .box_w = 6, .box_h = 9, .ofs_x = 2, .ofs_y = 0},
    {.bitmap_index = 181, .adv_w = 134, .box_w = 6, .box_h = 4, .ofs_x = 1, .ofs_y = 3},
    {.bitmap_index = 184, .adv_w = 134, .box_w = 6, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 191, .adv_w = 134, .box_w = 5, .box_h = 9, .ofs_x = 2, .ofs_y = 0},
    {.bitmap_index = 197, .adv_w = 134, .box_w = 8, .box_h = 11, .ofs_x = 1, .ofs_y = -2},
    {.bitmap_index = 208, .adv_w = 134, .box_w = 8, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 217, .adv_w = 134, .box_w = 7, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 225, .adv_w = 134, .box_w = 7, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 233, .adv_w = 134, .box_w = 7, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 241, .adv_w = 134, .box_w = 6, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 248, .adv_w = 134, .box_w = 6, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 255, .adv_w = 134, .box_w = 7, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 263, .adv_w = 134, .box_w = 7, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 271, .adv_w = 134, .box_w = 6, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 278, .adv_w = 134, .box_w = 6, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 285, .adv_w = 134, .box_w = 7, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 293, .adv_w = 134, .box_w = 6, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 300, .adv_w = 134, .box_w = 7, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 308, .adv_w = 134, .box_w = 7, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 316, .adv_w = 134, .box_w = 7, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 324, .adv_w = 134, .box_w = 7, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 332, .adv_w = 134, .box_w = 7, .box_h = 12, .ofs_x = 1, .ofs_y = -3},
    {.bitmap_index = 343, .adv_w = 134, .box_w = 7, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 351, .adv_w = 134, .box_w = 7, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 359, .adv_w = 134, .box_w = 8, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 368, .adv_w = 134, .box_w = 7, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 376, .adv_w = 134, .box_w = 8, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 385, .adv_w = 134, .box_w = 8, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 394, .adv_w = 134, .box_w = 8, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 403, .adv_w = 134, .box_w = 8, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 412, .adv_w = 134, .box_w = 7, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 420, .adv_w = 134, .box_w = 5, .box_h = 12, .ofs_x = 3, .ofs_y = -2},
    {.bitmap_index = 428, .adv_w = 134, .box_w = 6, .box_h = 13, .ofs_x = 1, .ofs_y = -3},
    {.bitmap_index = 438, .adv_w = 134, .box_w = 5, .box_h = 12, .ofs_x = 1, .ofs_y = -2},
    {.bitmap_index = 446, .adv_w = 134, .box_w = 6, .box_h = 6, .ofs_x = 1, .ofs_y = 4},
    {.bitmap_index = 451, .adv_w = 134, .box_w = 7, .box_h = 1, .ofs_x = 1, .ofs_y = -2},
    {.bitmap_index = 452, .adv_w = 134, .box_w = 3, .box_h = 3, .ofs_x = 2, .ofs_y = 8},
    {.bitmap_index = 454, .adv_w = 134, .box_w = 7, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 461, .adv_w = 134, .box_w = 7, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 470, .adv_w = 134, .box_w = 7, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 477, .adv_w = 134, .box_w = 7, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 486, .adv_w = 134, .box_w = 7, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 493, .adv_w = 134, .box_w = 7, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 502, .adv_w = 134, .box_w = 8, .box_h = 10, .ofs_x = 0, .ofs_y = -3},
    {.bitmap_index = 512, .adv_w = 134, .box_w = 7, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 521, .adv_w = 134, .box_w = 6, .box_h = 11, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 530, .adv_w = 134, .box_w = 6, .box_h = 14, .ofs_x = 1, .ofs_y = -3},
    {.bitmap_index = 541, .adv_w = 134, .box_w = 7, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 550, .adv_w = 134, .box_w = 7, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 559, .adv_w = 134, .box_w = 8, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 566, .adv_w = 134, .box_w = 7, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 573, .adv_w = 134, .box_w = 7, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 580, .adv_w = 134, .box_w = 7, .box_h = 10, .ofs_x = 1, .ofs_y = -3},
    {.bitmap_index = 589, .adv_w = 134, .box_w = 7, .box_h = 10, .ofs_x = 1, .ofs_y = -3},
    {.bitmap_index = 598, .adv_w = 134, .box_w = 6, .box_h = 7, .ofs_x = 2, .ofs_y = 0},
    {.bitmap_index = 604, .adv_w = 134, .box_w = 7, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 611, .adv_w = 134, .box_w = 7, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 619, .adv_w = 134, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 625, .adv_w = 134, .box_w = 8, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 632, .adv_w = 134, .box_w = 8, .box_h = 7, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 639, .adv_w = 134, .box_w = 7, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 646, .adv_w = 134, .box_w = 8, .box_h = 10, .ofs_x = 0, .ofs_y = -3},
    {.bitmap_index = 656, .adv_w = 134, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 662, .adv_w = 134, .box_w = 6, .box_h = 12, .ofs_x = 1, .ofs_y = -2},
    {.bitmap_index = 671, .adv_w = 134, .box_w = 2, .box_h = 14, .ofs_x = 3, .ofs_y = -3},
    {.bitmap_index = 675, .adv_w = 134, .box_w = 6, .box_h = 12, .ofs_x = 1, .ofs_y = -2},
    {.bitmap_index = 684, .adv_w = 134, .box_w = 7, .box_h = 2, .ofs_x = 1, .ofs_y = 4},
    {.bitmap_index = 686, .adv_w = 134, .box_w = 1, .box_h = 1, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 687, .adv_w = 134, .box_w = 3, .box_h = 10, .ofs_x = 3, .ofs_y = -3},
    {.bitmap_index = 691, .adv_w = 134, .box_w = 6, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 698, .adv_w = 134, .box_w = 7, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 706, .adv_w = 134, .box_w = 8, .box_h = 7, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 713, .adv_w = 134, .box_w = 8, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 722, .adv_w = 134, .box_w = 2, .box_h = 14, .ofs_x = 3, .ofs_y = -3},
    {.bitmap_index = 726, .adv_w = 134, .box_w = 7, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 735, .adv_w = 134, .box_w = 5, .box_h = 1, .ofs_x = 2, .ofs_y = 8},
    {.bitmap_index = 736, .adv_w = 134, .box_w = 8, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 745, .adv_w = 134, .box_w = 5, .box_h = 5, .ofs_x = 2, .ofs_y = 5},
    {.bitmap_index = 749, .adv_w = 134, .box_w = 7, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 756, .adv_w = 134, .box_w = 7, .box_h = 4, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 760, .adv_w = 134, .box_w = 6, .box_h = 1, .ofs_x = 1, .ofs_y = 4},
    {.bitmap_index = 761, .adv_w = 134, .box_w = 6, .box_h = 6, .ofs_x = 1, .ofs_y = 4},
    {.bitmap_index = 766, .adv_w = 134, .box_w = 4, .box_h = 1, .ofs_x = 2, .ofs_y = 8},
    {.bitmap_index = 767, .adv_w = 134, .box_w = 4, .box_h = 4, .ofs_x = 2, .ofs_y = 5},
    {.bitmap_index = 769, .adv_w = 134, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 775, .adv_w = 134, .box_w = 4, .box_h = 6, .ofs_x = 2, .ofs_y = 5},
    {.bitmap_index = 778, .adv_w = 134, .box_w = 4, .box_h = 6, .ofs_x = 2, .ofs_y = 5},
    {.bitmap_index = 781, .adv_w = 134, .box_w = 4, .box_h = 3, .ofs_x = 3, .ofs_y = 8},
    {.bitmap_index = 783, .adv_w = 134, .box_w = 7, .box_h = 10, .ofs_x = 1, .ofs_y = -3},
    {.bitmap_index = 792, .adv_w = 134, .box_w = 7, .box_h = 10, .ofs_x = 1, .ofs_y = -1},
    {.bitmap_index = 801, .adv_w = 134, .box_w = 3, .box_h = 3, .ofs_x = 3, .ofs_y = 3},
    {.bitmap_index = 803, .adv_w = 134, .box_w = 3, .box_h = 4, .ofs_x = 3, .ofs_y = -3},
    {.bitmap_index = 805, .adv_w = 134, .box_w = 5, .box_h = 6, .ofs_x = 2, .ofs_y = 5},
    {.bitmap_index = 809, .adv_w = 134, .box_w = 4, .box_h = 5, .ofs_x = 2, .ofs_y = 5},
    {.bitmap_index = 812, .adv_w = 134, .box_w = 7, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 819, .adv_w = 134, .box_w = 9, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 830, .adv_w = 134, .box_w = 8, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 839, .adv_w = 134, .box_w = 9, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 850, .adv_w = 134, .box_w = 5, .box_h = 10, .ofs_x = 1, .ofs_y = -3},
    {.bitmap_index = 857, .adv_w = 134, .box_w = 8, .box_h = 12, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 869, .adv_w = 134, .box_w = 8, .box_h = 12, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 881, .adv_w = 134, .box_w = 8, .box_h = 12, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 893, .adv_w = 134, .box_w = 7, .box_h = 12, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 904, .adv_w = 134, .box_w = 9, .box_h = 11, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 917, .adv_w = 134, .box_w = 7, .box_h = 12, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 928, .adv_w = 134, .box_w = 8, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 937, .adv_w = 134, .box_w = 7, .box_h = 12, .ofs_x = 1, .ofs_y = -3},
    {.bitmap_index = 948, .adv_w = 134, .box_w = 6, .box_h = 12, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 957, .adv_w = 134, .box_w = 6, .box_h = 12, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 966, .adv_w = 134, .box_w = 6, .box_h = 12, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 975, .adv_w = 134, .box_w = 6, .box_h = 11, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 984, .adv_w = 134, .box_w = 6, .box_h = 12, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 993, .adv_w = 134, .box_w = 6, .box_h = 12, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1002, .adv_w = 134, .box_w = 6, .box_h = 12, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1011, .adv_w = 134, .box_w = 6, .box_h = 11, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1020, .adv_w = 134, .box_w = 8, .box_h = 9, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1029, .adv_w = 134, .box_w = 7, .box_h = 12, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1040, .adv_w = 134, .box_w = 7, .box_h = 12, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1051, .adv_w = 134, .box_w = 7, .box_h = 12, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1062, .adv_w = 134, .box_w = 7, .box_h = 12, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1073, .adv_w = 134, .box_w = 7, .box_h = 12, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1084, .adv_w = 134, .box_w = 7, .box_h = 11, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1094, .adv_w = 134, .box_w = 6, .box_h = 6, .ofs_x = 1, .ofs_y = 2},
    {.bitmap_index = 1099, .adv_w = 134, .box_w = 7, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1107, .adv_w = 134, .box_w = 7, .box_h = 12, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1118, .adv_w = 134, .box_w = 7, .box_h = 12, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1129, .adv_w = 134, .box_w = 7, .box_h = 12, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1140, .adv_w = 134, .box_w = 7, .box_h = 11, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1150, .adv_w = 134, .box_w = 8, .box_h = 12, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1162, .adv_w = 134, .box_w = 7, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1170, .adv_w = 134, .box_w = 7, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1179, .adv_w = 134, .box_w = 7, .box_h = 11, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1189, .adv_w = 134, .box_w = 7, .box_h = 11, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1199, .adv_w = 134, .box_w = 7, .box_h = 11, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1209, .adv_w = 134, .box_w = 7, .box_h = 11, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1219, .adv_w = 134, .box_w = 7, .box_h = 11, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1229, .adv_w = 134, .box_w = 7, .box_h = 11, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1239, .adv_w = 134, .box_w = 8, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1246, .adv_w = 134, .box_w = 7, .box_h = 10, .ofs_x = 1, .ofs_y = -3},
    {.bitmap_index = 1255, .adv_w = 134, .box_w = 7, .box_h = 11, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1265, .adv_w = 134, .box_w = 7, .box_h = 11, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1275, .adv_w = 134, .box_w = 7, .box_h = 11, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1285, .adv_w = 134, .box_w = 7, .box_h = 11, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1295, .adv_w = 134, .box_w = 5, .box_h = 11, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1302, .adv_w = 134, .box_w = 6, .box_h = 11, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1311, .adv_w = 134, .box_w = 6, .box_h = 11, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1320, .adv_w = 134, .box_w = 6, .box_h = 11, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1329, .adv_w = 134, .box_w = 7, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1338, .adv_w = 134, .box_w = 7, .box_h = 11, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1348, .adv_w = 134, .box_w = 7, .box_h = 11, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1358, .adv_w = 134, .box_w = 7, .box_h = 11, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1368, .adv_w = 134, .box_w = 7, .box_h = 11, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1378, .adv_w = 134, .box_w = 7, .box_h = 11, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1388, .adv_w = 134, .box_w = 7, .box_h = 11, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1398, .adv_w = 134, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 2},
    {.bitmap_index = 1404, .adv_w = 134, .box_w = 7, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1411, .adv_w = 134, .box_w = 6, .box_h = 11, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1420, .adv_w = 134, .box_w = 6, .box_h = 11, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1429, .adv_w = 134, .box_w = 6, .box_h = 11, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1438, .adv_w = 134, .box_w = 6, .box_h = 11, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1447, .adv_w = 134, .box_w = 8, .box_h = 14, .ofs_x = 0, .ofs_y = -3},
    {.bitmap_index = 1461, .adv_w = 134, .box_w = 7, .box_h = 13, .ofs_x = 1, .ofs_y = -3},
    {.bitmap_index = 1473, .adv_w = 134, .box_w = 7, .box_h = 14, .ofs_x = 1, .ofs_y = -3},
    {.bitmap_index = 1486, .adv_w = 134, .box_w = 8, .box_h = 1, .ofs_x = 0, .ofs_y = 0}
};

/*---------------------
 *  CHARACTER MAPPING
 *--------------------*/



/*Collect the unicode lists and glyph_id offsets*/
static const lv_font_fmt_txt_cmap_t cmaps[] =
{
    {
        .range_start = 32, .range_length = 95, .glyph_id_start = 1,
        .unicode_list = NULL, .glyph_id_ofs_list = NULL, .list_length = 0, .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY
    },
    {
        .range_start = 160, .range_length = 96, .glyph_id_start = 96,
        .unicode_list = NULL, .glyph_id_ofs_list = NULL, .list_length = 0, .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY
    },
    {
        .range_start = 8230, .range_length = 1, .glyph_id_start = 192,
        .unicode_list = NULL, .glyph_id_ofs_list = NULL, .list_length = 0, .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY
    }
};



/*--------------------
 *  ALL CUSTOM DATA
 *--------------------*/

#if LVGL_VERSION_MAJOR == 8
/*Store all the custom data of the font*/
static  lv_font_fmt_txt_glyph_cache_t cache;
#endif

#if LVGL_VERSION_MAJOR >= 8
static const lv_font_fmt_txt_dsc_t font_dsc = {
#else
static lv_font_fmt_txt_dsc_t font_dsc = {
#endif
    .glyph_bitmap = glyph_bitmap,
    .glyph_dsc = glyph_dsc,
    .cmaps = cmaps,
    .kern_dsc = NULL,
    .kern_scale = 0,
    .cmap_num = 3,
    .bpp = 1,
    .kern_classes = 0,
    .bitmap_format = 0,
#if LVGL_VERSION_MAJOR == 8
    .cache = &cache
#endif
};



/*-----------------
 *  PUBLIC FONT
 *----------------*/

/*Initialize a public general font descriptor*/
#if LVGL_VERSION_MAJOR >= 8
const lv_font_t scp_700_14 = {
#else
lv_font_t scp_700_14 = {
#endif
    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt,    /*Function pointer to get glyph's data*/
    .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,    /*Function pointer to get glyph's bitmap*/
    .line_height = 15,          /*The maximum line height required by the font*/
    .base_line = 3,             /*Baseline measured from the bottom of the line*/
#if !(LVGL_VERSION_MAJOR == 6 && LVGL_VERSION_MINOR == 0)
    .subpx = LV_FONT_SUBPX_NONE,
#endif
#if LV_VERSION_CHECK(7, 4, 0) || LVGL_VERSION_MAJOR >= 8
    .underline_position = -1,
    .underline_thickness = 1,
#endif
    .dsc = &font_dsc,          /*The custom font data. Will be accessed by `get_glyph_bitmap/dsc` */
#if LV_VERSION_CHECK(8, 2, 0) || LVGL_VERSION_MAJOR >= 9
    .fallback = NULL,
#endif
    .user_data = NULL,
};



#endif /*#if SCP_700_14*/

