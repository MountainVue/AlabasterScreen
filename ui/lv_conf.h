/* LVGL configuration shared by every target. Options not set here take
 * LVGL's defaults from lv_conf_internal.h. */
#ifndef LV_CONF_H
#define LV_CONF_H

#define LV_COLOR_DEPTH 32

#define LV_USE_STDLIB_MALLOC LV_STDLIB_CLIB
#define LV_USE_STDLIB_STRING LV_STDLIB_CLIB
#define LV_USE_STDLIB_SPRINTF LV_STDLIB_CLIB

#define LV_USE_OS LV_OS_NONE
#define LV_USE_LOG 0

/* The UI ships its own fonts; Montserrat 14 is LVGL's required default. */
#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_DEFAULT &lv_font_montserrat_14

/* Three dots, as Alabaster truncates. */
#define LV_LABEL_DOT_NUM 3

/* Slicer thumbnails are PNG. */
#define LV_USE_LODEPNG 1

/* Camera pictures are JPEG. */
#define LV_USE_TJPGD 1

#ifdef __linux__
#define LV_USE_LINUX_FBDEV 1
#endif

/* A comma or a full stop with a space after it would put that space first on the next line. */
#define LV_TXT_BREAK_CHARS " -_)}"

#endif
