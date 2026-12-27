/*******************************************************************************
 * Size: 12 px
 * Bpp: 1
 * Opts: --font ../Alabaster/node_modules/@fontsource/source-code-pro/files/source-code-pro-latin-700-normal.woff -r 0x20-0x7E,0xA0-0xFF,0x2026 --size 12 --bpp 1 --format lvgl --no-compress --lv-include lvgl.h --lv-font-name scp_700_12 -o ui/fonts/scp_700_12.c
 ******************************************************************************/

#ifdef LV_LVGL_H_INCLUDE_SIMPLE
#include "lvgl.h"
#else
#include "lvgl.h"
#endif

#ifndef SCP_700_12
#define SCP_700_12 1
#endif

#if SCP_700_12

/*-----------------
 *    BITMAPS
 *----------------*/

/*Store the image of the glyphs*/
static LV_ATTRIBUTE_LARGE_CONST const uint8_t glyph_bitmap[] = {
    /* U+0020 " " */
    0x0,

    /* U+0021 "!" */
    0xff, 0xcf,

    /* U+0022 "\"" */
    0xde, 0xf7, 0xb0,

    /* U+0023 "#" */
    0x28, 0xaf, 0xd2, 0x4b, 0xf5, 0x14,

    /* U+0024 "$" */
    0x21, 0x3f, 0x8e, 0x1e, 0x7f, 0x21, 0x0,

    /* U+0025 "%" */
    0xe3, 0x4e, 0xa7, 0x0, 0xca, 0x74, 0x86,

    /* U+0026 "&" */
    0x71, 0xa3, 0x43, 0x8e, 0x5f, 0xb7, 0x3e,

    /* U+0027 "'" */
    0xff,

    /* U+0028 "(" */
    0x3, 0x6c, 0xcc, 0xcc, 0x66, 0x30,

    /* U+0029 ")" */
    0xc, 0x63, 0x33, 0x33, 0x66, 0xc0,

    /* U+002A "*" */
    0x21, 0x3e, 0xe5, 0x0,

    /* U+002B "+" */
    0x30, 0xcf, 0xcc, 0x30,

    /* U+002C "," */
    0xfd, 0xe8,

    /* U+002D "-" */
    0xfc,

    /* U+002E "." */
    0xff, 0x80,

    /* U+002F "/" */
    0x8, 0xc4, 0x63, 0x11, 0x88, 0xc6, 0x0,

    /* U+0030 "0" */
    0x7b, 0x3c, 0xff, 0xff, 0x34, 0x9e,

    /* U+0031 "1" */
    0x73, 0xc3, 0xc, 0x30, 0xc3, 0x3f,

    /* U+0032 "2" */
    0xf2, 0x61, 0x86, 0x31, 0xc6, 0x3f,

    /* U+0033 "3" */
    0x79, 0x30, 0xc3, 0x30, 0x30, 0xde,

    /* U+0034 "4" */
    0x38, 0xe7, 0x96, 0xdb, 0xf1, 0x86,

    /* U+0035 "5" */
    0x7d, 0x4, 0x1e, 0xc, 0x34, 0xde,

    /* U+0036 "6" */
    0x3d, 0x8c, 0x3e, 0xcf, 0x34, 0xde,

    /* U+0037 "7" */
    0xfc, 0x63, 0xc, 0x21, 0x86, 0x18,

    /* U+0038 "8" */
    0x7b, 0x3c, 0xde, 0x7b, 0x3c, 0xde,

    /* U+0039 "9" */
    0x7b, 0x2c, 0xf3, 0x7c, 0x31, 0xbc,

    /* U+003A ":" */
    0xff, 0x8f, 0xf8,

    /* U+003B ";" */
    0xff, 0x8f, 0xce, 0x80,

    /* U+003C "<" */
    0x1b, 0xb1, 0x87, 0xc, 0x20,

    /* U+003D "=" */
    0xfc, 0x0, 0x3f,

    /* U+003E ">" */
    0xc3, 0xe, 0x76, 0x60, 0x0,

    /* U+003F "?" */
    0xf0, 0xc6, 0x66, 0x1, 0x8c,

    /* U+0040 "@" */
    0x3c, 0x8e, 0x1d, 0xfb, 0x77, 0xe0, 0x20, 0x3c,

    /* U+0041 "A" */
    0x38, 0x70, 0xa3, 0x66, 0xcf, 0x91, 0xe3,

    /* U+0042 "B" */
    0xfb, 0x3c, 0xf3, 0xf3, 0x3c, 0xfe,

    /* U+0043 "C" */
    0x3d, 0x8c, 0x30, 0xc3, 0x6, 0x4f,

    /* U+0044 "D" */
    0xf3, 0x6c, 0xf3, 0xcf, 0x3d, 0xbc,

    /* U+0045 "E" */
    0xfb, 0xc, 0x30, 0xfb, 0xc, 0x3f,

    /* U+0046 "F" */
    0xfe, 0x31, 0x8f, 0xe3, 0x18,

    /* U+0047 "G" */
    0x3d, 0xac, 0x30, 0xdf, 0x36, 0xcf,

    /* U+0048 "H" */
    0xcf, 0x3c, 0xf3, 0xff, 0x3c, 0xf3,

    /* U+0049 "I" */
    0xf9, 0x8c, 0x63, 0x18, 0xdf,

    /* U+004A "J" */
    0x7c, 0x30, 0xc3, 0xc, 0x34, 0xde,

    /* U+004B "K" */
    0xcd, 0xb3, 0x47, 0x8f, 0x9b, 0x33, 0x66,

    /* U+004C "L" */
    0xc6, 0x31, 0x8c, 0x63, 0x1f,

    /* U+004D "M" */
    0xcf, 0xff, 0xff, 0xff, 0x3c, 0xf3,

    /* U+004E "N" */
    0xcf, 0xbe, 0xfb, 0xdf, 0x7d, 0xf3,

    /* U+004F "O" */
    0x79, 0x2c, 0xf3, 0xcf, 0x34, 0x9e,

    /* U+0050 "P" */
    0xfb, 0x3c, 0xf3, 0xfb, 0xc, 0x30,

    /* U+0051 "Q" */
    0x79, 0x2c, 0xf3, 0xcf, 0x37, 0xde, 0x30, 0x70,

    /* U+0052 "R" */
    0xfb, 0x3c, 0xf3, 0xfb, 0x6d, 0xb3,

    /* U+0053 "S" */
    0x7b, 0x2c, 0x3c, 0x78, 0x78, 0xbc,

    /* U+0054 "T" */
    0xfc, 0xc3, 0xc, 0x30, 0xc3, 0xc,

    /* U+0055 "U" */
    0xcf, 0x3c, 0xf3, 0xcf, 0x3c, 0xde,

    /* U+0056 "V" */
    0xc6, 0x8d, 0x93, 0x62, 0xc5, 0xe, 0x1c,

    /* U+0057 "W" */
    0xc7, 0x8f, 0x5e, 0xf7, 0xed, 0xdb, 0xb6,

    /* U+0058 "X" */
    0x66, 0xd8, 0xf1, 0xc3, 0x85, 0x9b, 0x63,

    /* U+0059 "Y" */
    0x66, 0x66, 0x24, 0x3c, 0x18, 0x18, 0x18, 0x18,

    /* U+005A "Z" */
    0xfc, 0x71, 0x8c, 0x31, 0x8c, 0x3f,

    /* U+005B "[" */
    0xfc, 0xcc, 0xcc, 0xcc, 0xcf,

    /* U+005C "\\" */
    0xc6, 0x10, 0xc2, 0x18, 0xc2, 0x18, 0x40,

    /* U+005D "]" */
    0xf3, 0x33, 0x33, 0x33, 0x3f,

    /* U+005E "^" */
    0x23, 0x94, 0xbc, 0x80,

    /* U+005F "_" */
    0xfc,

    /* U+0060 "`" */
    0x6, 0x30,

    /* U+0061 "a" */
    0xf8, 0x37, 0xf3, 0xcd, 0xf0,

    /* U+0062 "b" */
    0xc3, 0xf, 0xb3, 0xcf, 0x3c, 0xfe,

    /* U+0063 "c" */
    0x3f, 0x8c, 0x30, 0xe1, 0xf0,

    /* U+0064 "d" */
    0xc, 0x37, 0xf3, 0xcf, 0x3c, 0xdf,

    /* U+0065 "e" */
    0x7b, 0x3f, 0xf0, 0xc1, 0xf0,

    /* U+0066 "f" */
    0x3d, 0x8f, 0x98, 0x61, 0x86, 0x18,

    /* U+0067 "g" */
    0x3e, 0xd9, 0xb1, 0xc6, 0x7, 0xd8, 0xbe,

    /* U+0068 "h" */
    0xc3, 0xf, 0xb3, 0xcf, 0x3c, 0xf3,

    /* U+0069 "i" */
    0x3, 0xf, 0x33, 0x33, 0x30,

    /* U+006A "j" */
    0x3, 0xf, 0x33, 0x33, 0x33, 0xe0,

    /* U+006B "k" */
    0xc3, 0xc, 0xf6, 0xf3, 0xed, 0xb3,

    /* U+006C "l" */
    0xf0, 0xc3, 0xc, 0x30, 0xc3, 0x7,

    /* U+006D "m" */
    0xff, 0xef, 0xdf, 0xbf, 0x7e, 0xc0,

    /* U+006E "n" */
    0xfb, 0x3c, 0xf3, 0xcf, 0x30,

    /* U+006F "o" */
    0x7b, 0x3c, 0xf3, 0xcd, 0xe0,

    /* U+0070 "p" */
    0xfb, 0x3c, 0xf3, 0xcf, 0xec, 0x30,

    /* U+0071 "q" */
    0x7f, 0x3c, 0xf3, 0xcd, 0xf0, 0xc3,

    /* U+0072 "r" */
    0xff, 0x31, 0x8c, 0x60,

    /* U+0073 "s" */
    0x7b, 0x2f, 0x1e, 0x8b, 0xe0,

    /* U+0074 "t" */
    0x61, 0x8f, 0xd8, 0x61, 0x86, 0xf,

    /* U+0075 "u" */
    0xcf, 0x3c, 0xf3, 0xcd, 0xf0,

    /* U+0076 "v" */
    0x46, 0xc9, 0xb1, 0x63, 0x87, 0x0,

    /* U+0077 "w" */
    0xc7, 0xaf, 0xbb, 0x76, 0xcd, 0x80,

    /* U+0078 "x" */
    0x6c, 0x58, 0xe1, 0xc6, 0xcd, 0x80,

    /* U+0079 "y" */
    0x46, 0xc9, 0xb1, 0x43, 0x83, 0x4, 0x30,

    /* U+007A "z" */
    0xf9, 0x8c, 0xcc, 0x7c,

    /* U+007B "{" */
    0x3c, 0xc3, 0xc, 0x33, 0x3, 0xc, 0x30, 0xf0,

    /* U+007C "|" */
    0xff, 0xff, 0xff,

    /* U+007D "}" */
    0xf1, 0x8c, 0x63, 0x4, 0xc6, 0x37, 0x80,

    /* U+007E "~" */
    0xee, 0xe0,

    /* U+00A0 " " */
    0x0,

    /* U+00A1 "¡" */
    0xf3, 0xff,

    /* U+00A2 "¢" */
    0x10, 0xef, 0xb4, 0xd3, 0xe7, 0x84,

    /* U+00A3 "£" */
    0x3d, 0x86, 0x18, 0xf8, 0x86, 0x3f,

    /* U+00A4 "¤" */
    0x44, 0xf9, 0xb3, 0x67, 0xc8, 0x80,

    /* U+00A5 "¥" */
    0xcf, 0x37, 0x9e, 0xff, 0xf3, 0xc,

    /* U+00A6 "¦" */
    0xff, 0xc3, 0xff,

    /* U+00A7 "§" */
    0x79, 0x7, 0x3e, 0xcb, 0xa3, 0x86, 0xf0,

    /* U+00A8 "¨" */
    0xde, 0xc0,

    /* U+00A9 "©" */
    0x38, 0x8a, 0xef, 0x1e, 0x37, 0x51, 0x1c,

    /* U+00AA "ª" */
    0xf7, 0x9f,

    /* U+00AB "«" */
    0x1, 0x2d, 0xb6, 0x48, 0x0,

    /* U+00AC "¬" */
    0xfc, 0x30, 0xc0,

    /* U+00AD "­" */
    0xfc,

    /* U+00AE "®" */
    0x75, 0x6b, 0x37, 0x0,

    /* U+00AF "¯" */
    0xf0,

    /* U+00B0 "°" */
    0x79, 0xf0,

    /* U+00B1 "±" */
    0x30, 0xcf, 0xcc, 0x30, 0xf, 0xc0,

    /* U+00B2 "²" */
    0x71, 0x27,

    /* U+00B3 "³" */
    0x72, 0x17,

    /* U+00B4 "´" */
    0x4f, 0x0,

    /* U+00B5 "µ" */
    0xcd, 0x9b, 0x36, 0x6c, 0xdf, 0xf0, 0x60,

    /* U+00B6 "¶" */
    0x6f, 0xbe, 0xfb, 0x6c, 0x30, 0xc3,

    /* U+00B7 "·" */
    0xff, 0x80,

    /* U+00B8 "¸" */
    0x9c,

    /* U+00B9 "¹" */
    0xe2, 0x2f,

    /* U+00BA "º" */
    0x69, 0x9e,

    /* U+00BB "»" */
    0x1, 0x26, 0xdb, 0x48, 0x0,

    /* U+00BC "¼" */
    0xe4, 0xd9, 0xa0, 0x46, 0x9b, 0xc1, 0x0,

    /* U+00BD "½" */
    0xe5, 0xb6, 0x83, 0x67, 0x18, 0xc0,

    /* U+00BE "¾" */
    0xe0, 0x49, 0xa7, 0x40, 0x8f, 0x37, 0x82,

    /* U+00BF "¿" */
    0x31, 0x80, 0x66, 0x63, 0xf,

    /* U+00C0 "À" */
    0x20, 0x60, 0x1, 0xc3, 0x85, 0x1b, 0x36, 0x7c,
    0x8f, 0x18,

    /* U+00C1 "Á" */
    0x8, 0x30, 0x1, 0xc3, 0x85, 0x1b, 0x36, 0x7c,
    0x8f, 0x18,

    /* U+00C2 "Â" */
    0x38, 0x40, 0xe1, 0xc2, 0x8d, 0x9b, 0x3e, 0x47,
    0x8c,

    /* U+00C3 "Ã" */
    0x74, 0xb8, 0xe1, 0xc2, 0x8d, 0x9b, 0x3e, 0xc7,
    0x8c,

    /* U+00C4 "Ä" */
    0x6c, 0x0, 0xe1, 0xc6, 0xcd, 0x9b, 0x3e, 0xc7,
    0x8c,

    /* U+00C5 "Å" */
    0x30, 0x60, 0xc1, 0x83, 0x87, 0x1a, 0x36, 0x7d,
    0x9b, 0x10,

    /* U+00C6 "Æ" */
    0x1f, 0x3c, 0x3c, 0x2c, 0x6e, 0x7c, 0x4c, 0xcf,

    /* U+00C7 "Ç" */
    0x3d, 0x8c, 0x30, 0xc3, 0x97, 0xc4, 0x10, 0xc0,

    /* U+00C8 "È" */
    0x21, 0xc1, 0x3e, 0xc3, 0xc, 0x3e, 0xc3, 0xf,
    0xc0,

    /* U+00C9 "É" */
    0x10, 0xc2, 0x3e, 0xc3, 0xc, 0x3e, 0xc3, 0xf,
    0xc0,

    /* U+00CA "Ê" */
    0x31, 0x2f, 0xb0, 0xc3, 0xf, 0xb0, 0xc3, 0xf0,

    /* U+00CB "Ë" */
    0xd8, 0x3f, 0x8c, 0x63, 0xf8, 0xc7, 0xc0,

    /* U+00CC "Ì" */
    0x23, 0x85, 0xf3, 0x18, 0xc6, 0x31, 0xbe,

    /* U+00CD "Í" */
    0x11, 0x89, 0xf3, 0x18, 0xc6, 0x31, 0xbe,

    /* U+00CE "Î" */
    0x72, 0x3e, 0x63, 0x18, 0xc6, 0x37, 0xc0,

    /* U+00CF "Ï" */
    0xd8, 0x3e, 0x63, 0x18, 0xc6, 0x37, 0xc0,

    /* U+00D0 "Ð" */
    0x78, 0xd9, 0x9b, 0x3f, 0x6c, 0xdb, 0x3c,

    /* U+00D1 "Ñ" */
    0xeb, 0x6c, 0xfb, 0xef, 0xbf, 0xf7, 0xdf, 0x30,

    /* U+00D2 "Ò" */
    0x20, 0xc1, 0x1e, 0x4b, 0x3c, 0xf3, 0xcd, 0x27,
    0x80,

    /* U+00D3 "Ó" */
    0x10, 0xc2, 0x1e, 0x4b, 0x3c, 0xf3, 0xcd, 0x27,
    0x80,

    /* U+00D4 "Ô" */
    0x30, 0x7, 0x92, 0xcf, 0x3c, 0xf3, 0x49, 0xe0,

    /* U+00D5 "Õ" */
    0x6d, 0x77, 0x92, 0xcf, 0x3c, 0xf3, 0x49, 0xe0,

    /* U+00D6 "Ö" */
    0x78, 0x7, 0x92, 0xcf, 0x3c, 0xf3, 0x49, 0xe0,

    /* U+00D7 "×" */
    0xdb, 0x9d, 0xb0, 0x0,

    /* U+00D8 "Ø" */
    0x7d, 0x3d, 0xff, 0xef, 0xbc, 0xbe,

    /* U+00D9 "Ù" */
    0x20, 0xc1, 0x33, 0xcf, 0x3c, 0xf3, 0xcf, 0x37,
    0x80,

    /* U+00DA "Ú" */
    0x10, 0xc2, 0x33, 0xcf, 0x3c, 0xf3, 0xcf, 0x37,
    0x80,

    /* U+00DB "Û" */
    0x31, 0x2c, 0xf3, 0xcf, 0x3c, 0xf3, 0xcd, 0xe0,

    /* U+00DC "Ü" */
    0xd8, 0xc, 0xf3, 0xcf, 0x3c, 0xf3, 0xcd, 0xe0,

    /* U+00DD "Ý" */
    0x8, 0x18, 0x10, 0x66, 0x66, 0x24, 0x3c, 0x18,
    0x18, 0x18, 0x18,

    /* U+00DE "Þ" */
    0xc3, 0xf, 0xb3, 0xcf, 0xec, 0x30,

    /* U+00DF "ß" */
    0x73, 0x6d, 0xb4, 0xdb, 0x7c, 0xfe,

    /* U+00E0 "à" */
    0x1, 0x83, 0x0, 0xf8, 0x37, 0xf3, 0xcd, 0xf0,

    /* U+00E1 "á" */
    0x0, 0x63, 0x0, 0xf8, 0x37, 0xf3, 0xcd, 0xf0,

    /* U+00E2 "â" */
    0x39, 0xa0, 0x3e, 0xd, 0xfc, 0xf3, 0x7c,

    /* U+00E3 "ã" */
    0x2d, 0xe0, 0x3e, 0xd, 0xfc, 0xf3, 0x7c,

    /* U+00E4 "ä" */
    0x1, 0xb0, 0x3e, 0xd, 0xfc, 0xf3, 0x7c,

    /* U+00E5 "å" */
    0x10, 0xe0, 0x3e, 0xd, 0xfc, 0xf3, 0x7c,

    /* U+00E6 "æ" */
    0xec, 0x25, 0xfe, 0x8d, 0x9d, 0xc0,

    /* U+00E7 "ç" */
    0x7f, 0xc, 0x30, 0xf8, 0xe1, 0x4, 0x30,

    /* U+00E8 "è" */
    0x1, 0x83, 0x0, 0x7b, 0x3f, 0xf0, 0xc1, 0xf0,

    /* U+00E9 "é" */
    0x0, 0x63, 0x0, 0x7b, 0x3f, 0xf0, 0xc1, 0xf0,

    /* U+00EA "ê" */
    0x31, 0xa0, 0x1e, 0xcf, 0xfc, 0x30, 0x7c,

    /* U+00EB "ë" */
    0x1, 0xb0, 0x1e, 0xc7, 0xfc, 0x39, 0x7c,

    /* U+00EC "ì" */
    0x6, 0x30, 0xf3, 0x33, 0x33,

    /* U+00ED "í" */
    0x0, 0xcc, 0xf, 0x18, 0xc6, 0x31, 0x80,

    /* U+00EE "î" */
    0x72, 0x41, 0xe3, 0x18, 0xc6, 0x30,

    /* U+00EF "ï" */
    0x1, 0xb0, 0x3c, 0x30, 0xc3, 0xc, 0x30,

    /* U+00F0 "ð" */
    0x6c, 0xc5, 0x9f, 0xcf, 0x3c, 0xde,

    /* U+00F1 "ñ" */
    0xd, 0xe0, 0x3e, 0xcf, 0x3c, 0xf3, 0xcc,

    /* U+00F2 "ò" */
    0x1, 0x83, 0x0, 0x7b, 0x3c, 0xf3, 0xcd, 0xe0,

    /* U+00F3 "ó" */
    0x0, 0x63, 0x0, 0x7b, 0x3c, 0xf3, 0xcd, 0xe0,

    /* U+00F4 "ô" */
    0x31, 0xe0, 0x1e, 0xcf, 0x3c, 0xf3, 0x78,

    /* U+00F5 "õ" */
    0x9, 0xe0, 0x1e, 0xcf, 0x3c, 0xf3, 0x78,

    /* U+00F6 "ö" */
    0x1, 0xe0, 0x1e, 0xcf, 0x3c, 0xf3, 0x78,

    /* U+00F7 "÷" */
    0x30, 0xcf, 0xc0, 0x30, 0xc0,

    /* U+00F8 "ø" */
    0x7f, 0x7d, 0xfb, 0xef, 0xe0,

    /* U+00F9 "ù" */
    0x1, 0x83, 0x0, 0xcf, 0x3c, 0xf3, 0xcd, 0xf0,

    /* U+00FA "ú" */
    0x0, 0x63, 0x0, 0xcf, 0x3c, 0xf3, 0xcd, 0xf0,

    /* U+00FB "û" */
    0x31, 0x20, 0x33, 0xcf, 0x3c, 0xf3, 0x7c,

    /* U+00FC "ü" */
    0x3, 0x60, 0x33, 0xcf, 0x3c, 0xf3, 0x7c,

    /* U+00FD "ý" */
    0x8, 0x18, 0x60, 0x4, 0x6c, 0x9b, 0x14, 0x38,
    0x30, 0x43, 0x0,

    /* U+00FE "þ" */
    0xc3, 0xf, 0xb3, 0xcf, 0x3c, 0xfe, 0xc3, 0x0,

    /* U+00FF "ÿ" */
    0x0, 0xd8, 0x6, 0x34, 0x4d, 0x8a, 0x1c, 0x30,
    0x61, 0x80,

    /* U+2026 "…" */
    0xdb, 0xdb
};


/*---------------------
 *  GLYPH DESCRIPTION
 *--------------------*/

static const lv_font_fmt_txt_glyph_dsc_t glyph_dsc[] = {
    {.bitmap_index = 0, .adv_w = 0, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0} /* id = 0 reserved */,
    {.bitmap_index = 0, .adv_w = 115, .box_w = 1, .box_h = 1, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 1, .adv_w = 115, .box_w = 2, .box_h = 8, .ofs_x = 2, .ofs_y = 0},
    {.bitmap_index = 3, .adv_w = 115, .box_w = 5, .box_h = 4, .ofs_x = 1, .ofs_y = 4},
    {.bitmap_index = 6, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 12, .adv_w = 115, .box_w = 5, .box_h = 10, .ofs_x = 1, .ofs_y = -1},
    {.bitmap_index = 19, .adv_w = 115, .box_w = 7, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 26, .adv_w = 115, .box_w = 7, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 33, .adv_w = 115, .box_w = 2, .box_h = 4, .ofs_x = 3, .ofs_y = 4},
    {.bitmap_index = 34, .adv_w = 115, .box_w = 4, .box_h = 11, .ofs_x = 2, .ofs_y = -2},
    {.bitmap_index = 40, .adv_w = 115, .box_w = 4, .box_h = 11, .ofs_x = 2, .ofs_y = -2},
    {.bitmap_index = 46, .adv_w = 115, .box_w = 5, .box_h = 6, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 50, .adv_w = 115, .box_w = 6, .box_h = 5, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 54, .adv_w = 115, .box_w = 3, .box_h = 5, .ofs_x = 2, .ofs_y = -3},
    {.bitmap_index = 56, .adv_w = 115, .box_w = 6, .box_h = 1, .ofs_x = 1, .ofs_y = 3},
    {.bitmap_index = 57, .adv_w = 115, .box_w = 3, .box_h = 3, .ofs_x = 2, .ofs_y = 0},
    {.bitmap_index = 59, .adv_w = 115, .box_w = 5, .box_h = 10, .ofs_x = 1, .ofs_y = -2},
    {.bitmap_index = 66, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 72, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 78, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 84, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 90, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 96, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 102, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 108, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 114, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 120, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 126, .adv_w = 115, .box_w = 3, .box_h = 7, .ofs_x = 2, .ofs_y = 0},
    {.bitmap_index = 129, .adv_w = 115, .box_w = 3, .box_h = 9, .ofs_x = 2, .ofs_y = -3},
    {.bitmap_index = 133, .adv_w = 115, .box_w = 5, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 138, .adv_w = 115, .box_w = 6, .box_h = 4, .ofs_x = 1, .ofs_y = 2},
    {.bitmap_index = 141, .adv_w = 115, .box_w = 5, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 146, .adv_w = 115, .box_w = 5, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 151, .adv_w = 115, .box_w = 7, .box_h = 9, .ofs_x = 1, .ofs_y = -1},
    {.bitmap_index = 159, .adv_w = 115, .box_w = 7, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 166, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 172, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 178, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 184, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 190, .adv_w = 115, .box_w = 5, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 195, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 201, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 207, .adv_w = 115, .box_w = 5, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 212, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 218, .adv_w = 115, .box_w = 7, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 225, .adv_w = 115, .box_w = 5, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 230, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 236, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 242, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 248, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 254, .adv_w = 115, .box_w = 6, .box_h = 10, .ofs_x = 1, .ofs_y = -2},
    {.bitmap_index = 262, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 268, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 274, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 280, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 286, .adv_w = 115, .box_w = 7, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 293, .adv_w = 115, .box_w = 7, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 300, .adv_w = 115, .box_w = 7, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 307, .adv_w = 115, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 315, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 321, .adv_w = 115, .box_w = 4, .box_h = 10, .ofs_x = 2, .ofs_y = -2},
    {.bitmap_index = 326, .adv_w = 115, .box_w = 5, .box_h = 10, .ofs_x = 1, .ofs_y = -2},
    {.bitmap_index = 333, .adv_w = 115, .box_w = 4, .box_h = 10, .ofs_x = 1, .ofs_y = -2},
    {.bitmap_index = 338, .adv_w = 115, .box_w = 5, .box_h = 5, .ofs_x = 1, .ofs_y = 3},
    {.bitmap_index = 342, .adv_w = 115, .box_w = 6, .box_h = 1, .ofs_x = 1, .ofs_y = -2},
    {.bitmap_index = 343, .adv_w = 115, .box_w = 4, .box_h = 3, .ofs_x = 1, .ofs_y = 7},
    {.bitmap_index = 345, .adv_w = 115, .box_w = 6, .box_h = 6, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 350, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 356, .adv_w = 115, .box_w = 6, .box_h = 6, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 361, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 367, .adv_w = 115, .box_w = 6, .box_h = 6, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 372, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 378, .adv_w = 115, .box_w = 7, .box_h = 8, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 385, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 391, .adv_w = 115, .box_w = 4, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 396, .adv_w = 115, .box_w = 4, .box_h = 11, .ofs_x = 1, .ofs_y = -2},
    {.bitmap_index = 402, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 408, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 414, .adv_w = 115, .box_w = 7, .box_h = 6, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 420, .adv_w = 115, .box_w = 6, .box_h = 6, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 425, .adv_w = 115, .box_w = 6, .box_h = 6, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 430, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = -2},
    {.bitmap_index = 436, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = -2},
    {.bitmap_index = 442, .adv_w = 115, .box_w = 5, .box_h = 6, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 446, .adv_w = 115, .box_w = 6, .box_h = 6, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 451, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 457, .adv_w = 115, .box_w = 6, .box_h = 6, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 462, .adv_w = 115, .box_w = 7, .box_h = 6, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 468, .adv_w = 115, .box_w = 7, .box_h = 6, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 474, .adv_w = 115, .box_w = 7, .box_h = 6, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 480, .adv_w = 115, .box_w = 7, .box_h = 8, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 487, .adv_w = 115, .box_w = 5, .box_h = 6, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 491, .adv_w = 115, .box_w = 6, .box_h = 10, .ofs_x = 1, .ofs_y = -2},
    {.bitmap_index = 499, .adv_w = 115, .box_w = 2, .box_h = 12, .ofs_x = 3, .ofs_y = -3},
    {.bitmap_index = 502, .adv_w = 115, .box_w = 5, .box_h = 10, .ofs_x = 1, .ofs_y = -2},
    {.bitmap_index = 509, .adv_w = 115, .box_w = 6, .box_h = 2, .ofs_x = 1, .ofs_y = 3},
    {.bitmap_index = 511, .adv_w = 115, .box_w = 1, .box_h = 1, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 512, .adv_w = 115, .box_w = 2, .box_h = 8, .ofs_x = 2, .ofs_y = -2},
    {.bitmap_index = 514, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 520, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 526, .adv_w = 115, .box_w = 7, .box_h = 6, .ofs_x = 0, .ofs_y = 1},
    {.bitmap_index = 532, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 538, .adv_w = 115, .box_w = 2, .box_h = 12, .ofs_x = 3, .ofs_y = -3},
    {.bitmap_index = 541, .adv_w = 115, .box_w = 6, .box_h = 9, .ofs_x = 1, .ofs_y = -1},
    {.bitmap_index = 548, .adv_w = 115, .box_w = 5, .box_h = 2, .ofs_x = 1, .ofs_y = 7},
    {.bitmap_index = 550, .adv_w = 115, .box_w = 7, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 557, .adv_w = 115, .box_w = 4, .box_h = 4, .ofs_x = 2, .ofs_y = 5},
    {.bitmap_index = 559, .adv_w = 115, .box_w = 6, .box_h = 6, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 564, .adv_w = 115, .box_w = 6, .box_h = 3, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 567, .adv_w = 115, .box_w = 6, .box_h = 1, .ofs_x = 1, .ofs_y = 3},
    {.bitmap_index = 568, .adv_w = 115, .box_w = 5, .box_h = 5, .ofs_x = 1, .ofs_y = 3},
    {.bitmap_index = 572, .adv_w = 115, .box_w = 4, .box_h = 1, .ofs_x = 2, .ofs_y = 7},
    {.bitmap_index = 573, .adv_w = 115, .box_w = 4, .box_h = 3, .ofs_x = 2, .ofs_y = 5},
    {.bitmap_index = 575, .adv_w = 115, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 581, .adv_w = 115, .box_w = 4, .box_h = 4, .ofs_x = 1, .ofs_y = 5},
    {.bitmap_index = 583, .adv_w = 115, .box_w = 4, .box_h = 4, .ofs_x = 1, .ofs_y = 5},
    {.bitmap_index = 585, .adv_w = 115, .box_w = 3, .box_h = 3, .ofs_x = 3, .ofs_y = 7},
    {.bitmap_index = 587, .adv_w = 115, .box_w = 7, .box_h = 8, .ofs_x = 1, .ofs_y = -2},
    {.bitmap_index = 594, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 600, .adv_w = 115, .box_w = 3, .box_h = 3, .ofs_x = 2, .ofs_y = 3},
    {.bitmap_index = 602, .adv_w = 115, .box_w = 2, .box_h = 3, .ofs_x = 3, .ofs_y = -3},
    {.bitmap_index = 603, .adv_w = 115, .box_w = 4, .box_h = 4, .ofs_x = 2, .ofs_y = 5},
    {.bitmap_index = 605, .adv_w = 115, .box_w = 4, .box_h = 4, .ofs_x = 2, .ofs_y = 5},
    {.bitmap_index = 607, .adv_w = 115, .box_w = 6, .box_h = 6, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 612, .adv_w = 115, .box_w = 7, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 619, .adv_w = 115, .box_w = 6, .box_h = 7, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 625, .adv_w = 115, .box_w = 7, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 632, .adv_w = 115, .box_w = 5, .box_h = 8, .ofs_x = 1, .ofs_y = -2},
    {.bitmap_index = 637, .adv_w = 115, .box_w = 7, .box_h = 11, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 647, .adv_w = 115, .box_w = 7, .box_h = 11, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 657, .adv_w = 115, .box_w = 7, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 666, .adv_w = 115, .box_w = 7, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 675, .adv_w = 115, .box_w = 7, .box_h = 10, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 684, .adv_w = 115, .box_w = 7, .box_h = 11, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 694, .adv_w = 115, .box_w = 8, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 702, .adv_w = 115, .box_w = 6, .box_h = 10, .ofs_x = 1, .ofs_y = -2},
    {.bitmap_index = 710, .adv_w = 115, .box_w = 6, .box_h = 11, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 719, .adv_w = 115, .box_w = 6, .box_h = 11, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 728, .adv_w = 115, .box_w = 6, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 736, .adv_w = 115, .box_w = 5, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 743, .adv_w = 115, .box_w = 5, .box_h = 11, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 750, .adv_w = 115, .box_w = 5, .box_h = 11, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 757, .adv_w = 115, .box_w = 5, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 764, .adv_w = 115, .box_w = 5, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 771, .adv_w = 115, .box_w = 7, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 778, .adv_w = 115, .box_w = 6, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 786, .adv_w = 115, .box_w = 6, .box_h = 11, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 795, .adv_w = 115, .box_w = 6, .box_h = 11, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 804, .adv_w = 115, .box_w = 6, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 812, .adv_w = 115, .box_w = 6, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 820, .adv_w = 115, .box_w = 6, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 828, .adv_w = 115, .box_w = 5, .box_h = 5, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 832, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 838, .adv_w = 115, .box_w = 6, .box_h = 11, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 847, .adv_w = 115, .box_w = 6, .box_h = 11, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 856, .adv_w = 115, .box_w = 6, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 864, .adv_w = 115, .box_w = 6, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 872, .adv_w = 115, .box_w = 8, .box_h = 11, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 883, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 889, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 895, .adv_w = 115, .box_w = 6, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 903, .adv_w = 115, .box_w = 6, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 911, .adv_w = 115, .box_w = 6, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 918, .adv_w = 115, .box_w = 6, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 925, .adv_w = 115, .box_w = 6, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 932, .adv_w = 115, .box_w = 6, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 939, .adv_w = 115, .box_w = 7, .box_h = 6, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 945, .adv_w = 115, .box_w = 6, .box_h = 9, .ofs_x = 1, .ofs_y = -3},
    {.bitmap_index = 952, .adv_w = 115, .box_w = 6, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 960, .adv_w = 115, .box_w = 6, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 968, .adv_w = 115, .box_w = 6, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 975, .adv_w = 115, .box_w = 6, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 982, .adv_w = 115, .box_w = 4, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 987, .adv_w = 115, .box_w = 5, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 994, .adv_w = 115, .box_w = 5, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1000, .adv_w = 115, .box_w = 6, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1007, .adv_w = 115, .box_w = 6, .box_h = 8, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1013, .adv_w = 115, .box_w = 6, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1020, .adv_w = 115, .box_w = 6, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1028, .adv_w = 115, .box_w = 6, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1036, .adv_w = 115, .box_w = 6, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1043, .adv_w = 115, .box_w = 6, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1050, .adv_w = 115, .box_w = 6, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1057, .adv_w = 115, .box_w = 6, .box_h = 6, .ofs_x = 1, .ofs_y = 1},
    {.bitmap_index = 1062, .adv_w = 115, .box_w = 6, .box_h = 6, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1067, .adv_w = 115, .box_w = 6, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1075, .adv_w = 115, .box_w = 6, .box_h = 10, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1083, .adv_w = 115, .box_w = 6, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1090, .adv_w = 115, .box_w = 6, .box_h = 9, .ofs_x = 1, .ofs_y = 0},
    {.bitmap_index = 1097, .adv_w = 115, .box_w = 7, .box_h = 12, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 1108, .adv_w = 115, .box_w = 6, .box_h = 10, .ofs_x = 1, .ofs_y = -2},
    {.bitmap_index = 1116, .adv_w = 115, .box_w = 7, .box_h = 11, .ofs_x = 0, .ofs_y = -2},
    {.bitmap_index = 1126, .adv_w = 115, .box_w = 8, .box_h = 2, .ofs_x = 0, .ofs_y = 0}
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
const lv_font_t scp_700_12 = {
#else
lv_font_t scp_700_12 = {
#endif
    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt,    /*Function pointer to get glyph's data*/
    .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,    /*Function pointer to get glyph's bitmap*/
    .line_height = 14,          /*The maximum line height required by the font*/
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



#endif /*#if SCP_700_12*/

