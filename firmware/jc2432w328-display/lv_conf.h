/**
 * @file lv_conf.h
 * LVGL v8 configuration for the CYD Display firmware.
 *
 * This header is picked up by the LVGL library when both
 * -DLVGL_CONF_INCLUDE_SIMPLE and -DLV_CONF_INCLUDE_SIMPLE are set in
 * platformio.ini build_flags.  It must live in the sketch directory so that
 * the Arduino / PlatformIO include path resolves it before the in-library
 * template.
 *
 * Only the settings relevant to this project are changed from their defaults.
 * Refer to the full lv_conf_template.h in the LVGL source tree for every
 * available knob.
 */

#if 1  /* Set to 0 to disable the whole lv_conf.h — do NOT disable here */

#ifndef LV_CONF_H
#define LV_CONF_H

#include <stdint.h>

// =============================================================================
// ── Color settings ────────────────────────────────────────────────────────────
// =============================================================================

/* Color depth: 1 (1 byte/px), 8 (RGB233), 16 (RGB565), 32 (ARGB8888) */
#define LV_COLOR_DEPTH  16

/* Swap the 2 bytes of RGB565 color when sending to the display.
 * Set to 1 if your display shows wrong colors; ILI9341 via LovyanGFX does
 * its own byte-order management so we leave this at 0. */
#define LV_COLOR_16_SWAP  0

/* Enable features to use LV_COLOR_CHROMA_KEY color in graphics.
 * 0: LV_COLOR_CHROMA_KEY is ignored; 1: image pixels with chroma key
 * color will be transparent. */
#define LV_COLOR_SCREEN_TRANSP  0

/* Images pixels with this color will not be drawn (chroma keying) */
#define LV_COLOR_CHROMA_KEY  lv_color_hex(0x00ff00)

// =============================================================================
// ── Memory settings ───────────────────────────────────────────────────────────
// =============================================================================

/* Size of the memory available for `lv_mem_alloc()` in bytes (>= 2kB) */
#define LV_MEM_SIZE  (48U * 1024U)   /* 48 KB — sufficient for all widgets */

/* Set an address for the memory pool instead of allocating it as an array.
 * Can be in external SRAM too. */
#define LV_MEM_ADR  0   /* 0: unused (use a global array) */

/* Instead of an address give a memory allocator that will be called to get a
 * memory pool for LVGL. E.g. my_malloc */
#define LV_MEM_CUSTOM  0

// =============================================================================
// ── Hardware acceleration ─────────────────────────────────────────────────────
// =============================================================================

/* Use STM32's DMA2D (ChromART) GPU. Requires prior STM32 HAL setup. */
#define LV_USE_GPU_STM32_DMA2D  0

/* Use NXP's PXP GPU iMX RTxxx platforms */
#define LV_USE_GPU_NXP_PXP  0

/* Use NXP's VG-Lite GPU iMX RTxxx platforms */
#define LV_USE_GPU_NXP_VG_LITE  0

/* Use SDL renderer API */
#define LV_USE_GPU_SDL  0

// =============================================================================
// ── HAL settings ──────────────────────────────────────────────────────────────
// =============================================================================

/* Default display refresh period (ms).  lv_timer_handler() should be called
 * more frequently than this. */
#define LV_DISP_DEF_REFR_PERIOD   30   /* ms */

/* Input device read period in ms */
#define LV_INDEV_DEF_READ_PERIOD  30   /* ms */

/* Use a custom tick source that tells the elapsed time in milliseconds.
* Enabling this removes the need to call lv_tick_inc() manually.
 * Here we hook it to Arduino's millis() via esp_timer in the main sketch.
 * Disabled: lv_tick_inc() is called manually every 5 ms via an esp_timer
 * periodic callback in main.cpp (lvgl_tick_cb). */
#define LV_TICK_CUSTOM  0
#if LV_TICK_CUSTOM
    #define LV_TICK_CUSTOM_INCLUDE  "Arduino.h"
    /* Expression (in ms) that returns the elapsed time since power-on */
    #define LV_TICK_CUSTOM_SYS_TIME_EXPR  (millis())
#endif

/* Default Dot Per Inch.  Used to initialise default sizes such as widgets.
 * (Not critical for fixed-size widgets but must be a plausible value.) */
#define LV_DPI_DEF  130  /* px/inch */

// =============================================================================
// ── Feature configuration ─────────────────────────────────────────────────────
// =============================================================================

/* 1: Enable the Animations */
#define LV_USE_ANIMATION  1

/* 1: Enable shadow drawing */
#define LV_USE_SHADOW  0   /* Disabled — expensive on low-end ESP32 */

/* 1: Enable object groups (for keyboard/encoder navigation) */
#define LV_USE_GROUP  1

/* 1: Enable GPU interface */
#define LV_USE_GPU  0

/* 1: Enable file system (used by image decoder) */
#define LV_USE_FILESYSTEM  0

/* 1: Add a `user_data` to drivers and objects */
#define LV_USE_USER_DATA  1

/* 1: Enable and configure the built in assert handler */
#define LV_USE_ASSERT_NULL           1
#define LV_USE_ASSERT_MALLOC         1
#define LV_USE_ASSERT_STYLE          0
#define LV_USE_ASSERT_MEM_INTEGRITY  0
#define LV_USE_ASSERT_OBJ            0

/* Handler to call if an `assert` fails.  Defaults to abort(). */
#define LV_ASSERT_HANDLER_INCLUDE  <stdint.h>
#define LV_ASSERT_HANDLER          while(1);   /* Halt on assert — easy to catch in debugger */

// =============================================================================
// ── Logging ───────────────────────────────────────────────────────────────────
// =============================================================================

/* Disable LVGL's internal logging in release firmware.
 * Set to 1 and configure LV_LOG_PRINTF to route to Serial for debugging. */
#define LV_USE_LOG  0
#if LV_USE_LOG
    /* lv_log_level_t enum: TRACE=0, INFO=1, WARN=2, ERROR=3, USER=4, NONE=5 */
    #define LV_LOG_LEVEL  LV_LOG_LEVEL_WARN
    /* 1: Print log with printf (set to 0 to forward via lv_log_register_print_cb) */
    #define LV_LOG_PRINTF  1
    /* Enable/disable LV_LOG_TRACE in parts. */
    #define LV_LOG_TRACE_MEM        0
    #define LV_LOG_TRACE_TIMER      0
    #define LV_LOG_TRACE_INDEV      0
    #define LV_LOG_TRACE_DISP_REFR  0
    #define LV_LOG_TRACE_EVENT      0
    #define LV_LOG_TRACE_OBJ_CREATE 0
    #define LV_LOG_TRACE_LAYOUT     0
    #define LV_LOG_TRACE_ANIM       0
#endif

// =============================================================================
// ── Display resolution maximums ───────────────────────────────────────────────
// =============================================================================

/* Maximum horizontal and vertical resolution to support by the library.
 * Only rectangular screens. */
#define LV_HOR_RES_MAX  240
#define LV_VER_RES_MAX  320

// =============================================================================
// ── Widget enable flags ───────────────────────────────────────────────────────
// =============================================================================

/* Arc — used for the PM gauge rings */
#define LV_USE_ARC   1

/* Bar — used for VOC indicator */
#define LV_USE_BAR   1

/* Button */
#define LV_USE_BTN   1

/* Button matrix — required by LV_USE_MSGBOX */
#define LV_USE_BTNMATRIX  1

/* Calendar */
#define LV_USE_CALENDAR  0

/* Canvas */
#define LV_USE_CANVAS  0

/* Checkbox */
#define LV_USE_CHECKBOX  0

/* Chart — not used; disable to save flash */
#define LV_USE_CHART  0

/* Container / base object */
#define LV_USE_CONT  1   /* v8 uses lv_obj as generic container */

/* Colorwheel */
#define LV_USE_COLORWHEEL  0

/* Dropdown */
#define LV_USE_DROPDOWN  0

/* Image */
#define LV_USE_IMG  0

/* Label — used extensively */
#define LV_USE_LABEL  1
#if LV_USE_LABEL
    /* Enables recoloring of label text parts via # color # syntax */
    #define LV_LABEL_TEXT_SELECTION  1
    #define LV_LABEL_LONG_TXT_HINT   1
#endif

/* Line */
#define LV_USE_LINE  0

/* LED */
#define LV_USE_LED  0

/* List */
#define LV_USE_LIST  0

/* Menu */
#define LV_USE_MENU  0

/* Meter — available if needed for circular gauges */
#define LV_USE_METER  1

/* Message box */
#define LV_USE_MSGBOX  1   /* Used for alert overlay */

/* Roller */
#define LV_USE_ROLLER  0

/* Slider */
#define LV_USE_SLIDER  0

/* Span */
#define LV_USE_SPAN  0

/* Spinbox */
#define LV_USE_SPINBOX  0

/* Spinner — used for "connecting" animation */
#define LV_USE_SPINNER  1

/* Switch */
#define LV_USE_SWITCH  0

/* Textarea */
#define LV_USE_TEXTAREA  0

/* Table */
#define LV_USE_TABLE  0

/* Tabview */
#define LV_USE_TABVIEW  0

/* Tileview */
#define LV_USE_TILEVIEW  0

/* Window */
#define LV_USE_WIN  0

// =============================================================================
// ── Themes ────────────────────────────────────────────────────────────────────
// =============================================================================

/* Enable the default theme */
#define LV_USE_THEME_DEFAULT  1
#if LV_USE_THEME_DEFAULT
    /* 0: Light mode, 1: Dark mode */
    #define LV_THEME_DEFAULT_DARK  1
    /* 1: Enable grow on press */
    #define LV_THEME_DEFAULT_GROW  1
    /* Default transition time in ms */
    #define LV_THEME_DEFAULT_TRANSITION_TIME  80
#endif

/* A simple, impressive and very complete theme */
#define LV_USE_THEME_BASIC  1

/* A theme designed for monochrome displays */
#define LV_USE_THEME_MONO  0

// =============================================================================
// ── Layouts ───────────────────────────────────────────────────────────────────
// =============================================================================

/* A layout similar to Flexbox in CSS */
#define LV_USE_FLEX  1

/* A layout similar to Grid in CSS */
#define LV_USE_GRID  1

// =============================================================================
// ── Font usage ────────────────────────────────────────────────────────────────
// =============================================================================

/* Montserrat fonts — embedded as pixel data in the LVGL library.
 * Enable only the sizes actually used to minimise flash consumption. */
#define LV_FONT_MONTSERRAT_8   0
#define LV_FONT_MONTSERRAT_10  0
#define LV_FONT_MONTSERRAT_12  1   /* Status bar small text */
#define LV_FONT_MONTSERRAT_14  1   /* Card labels */
#define LV_FONT_MONTSERRAT_16  0
#define LV_FONT_MONTSERRAT_18  1   /* Section headings */
#define LV_FONT_MONTSERRAT_20  0
#define LV_FONT_MONTSERRAT_22  0
#define LV_FONT_MONTSERRAT_24  1   /* Arc center value display */
#define LV_FONT_MONTSERRAT_26  0
#define LV_FONT_MONTSERRAT_28  0
#define LV_FONT_MONTSERRAT_30  0
#define LV_FONT_MONTSERRAT_32  0
#define LV_FONT_MONTSERRAT_34  0
#define LV_FONT_MONTSERRAT_36  0
#define LV_FONT_MONTSERRAT_38  0
#define LV_FONT_MONTSERRAT_40  0
#define LV_FONT_MONTSERRAT_42  0
#define LV_FONT_MONTSERRAT_44  0
#define LV_FONT_MONTSERRAT_46  0
#define LV_FONT_MONTSERRAT_48  0

/* Demonstrate special fonts */
#define LV_FONT_MONTSERRAT_12_SUBPX       0
#define LV_FONT_MONTSERRAT_28_COMPRESSED  0
#define LV_FONT_DEJAVU_16_PERSIAN_HEBREW  0
#define LV_FONT_SIMSUN_16_CJK            0

/* Pixel-perfect fonts */
#define LV_FONT_UNSCII_8   0
#define LV_FONT_UNSCII_16  0

/* Optionally declare custom fonts here.
 * You can use these fonts as default font too and they will be available
 * globally.  E.g. #define LV_FONT_CUSTOM_DECLARE  LV_FONT_DECLARE(my_font_1) \
 *                                                  LV_FONT_DECLARE(my_font_2) */
#define LV_FONT_CUSTOM_DECLARE

/* Default font — used by most widgets if no font is explicitly set */
#define LV_FONT_DEFAULT  &lv_font_montserrat_14

/* Enable built-in support for rendering characters in a font that do not
 * have a glyph (show a box instead). */
#define LV_USE_FONT_PLACEHOLDER  1

// =============================================================================
// ── Text settings ─────────────────────────────────────────────────────────────
// =============================================================================

/* Select a character encoding for strings.
 * Your IDE or editor should have the same character encoding. */
#define LV_TXT_ENC  LV_TXT_ENC_UTF8

/* Can break (wrap) texts on these chars */
#define LV_TXT_BREAK_CHARS  " ,.;:-_"

/* If a word is at least this long, will break wherever "prettiest"
 * To disable, set to a very big value (e.g. 100) */
#define LV_TXT_LINE_BREAK_LONG_LEN  0

/* Minimum number of characters in a long word to put on a line before a break.
 * Depends on LV_TXT_LINE_BREAK_LONG_LEN. */
#define LV_TXT_LINE_BREAK_LONG_PRE_MIN_LEN  3

/* Minimum number of characters in a long word to put on a line after a break.
 * Depends on LV_TXT_LINE_BREAK_LONG_LEN. */
#define LV_TXT_LINE_BREAK_LONG_POST_MIN_LEN  3

/* The control character to use for signalling text re-color.
 * E.g. "This is #ff0000 red# text" */
#define LV_TXT_COLOR_CMD  "#"

/* Support bidirectional texts.  Requires ~2.8 KB additional flash. */
#define LV_USE_BIDI  0

/* Enable Arabic/Persian processing.  Requires ~3.8 KB additional flash. */
#define LV_USE_ARABIC_PERSIAN_CHARS  0

// =============================================================================
// ── Widget related ────────────────────────────────────────────────────────────
// =============================================================================

/* Documentation of the widgets is available at:
 * https://docs.lvgl.io/master/widgets/index.html */

/* Extra widgets — disable unused ones to avoid dependency errors.
 * lv_animimg requires LV_USE_IMG; lv_keyboard requires LV_USE_BTNMATRIX +
 * LV_USE_TEXTAREA.  Neither widget is used in this project. */
#define LV_USE_ANIMIMG   0
#define LV_USE_KEYBOARD  0

/* 1: Make "gridnav" part of groups to allow arrow-key navigation in grids */
#define LV_USE_GRIDNAV  0

/* 1: Enable lv_obj fragment */
#define LV_USE_FRAGMENT  0

/* 1: Support using images as font in label or span widgets */
#define LV_USE_IMGFONT  0

/* 1: Enable a API to attach user data to events */
#define LV_USE_OBSERVER  0

/* 1: Enable Pinyin input method */
#define LV_USE_IME_PINYIN  0

#endif /* LV_CONF_H */
#endif /* End of "Content enable" */
