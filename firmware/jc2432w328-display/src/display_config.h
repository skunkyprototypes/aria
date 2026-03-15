// =============================================================================
// display_config.h — LovyanGFX LGFX class and LVGL driver registration
//
// Defines:
//   • LGFX  — LovyanGFX device class configured for the JC2432W328 CYD board
//             (ILI9341 panel, SPI bus on VSPI pins, PWM backlight on GPIO27)
//   • tft   — global LGFX instance (extern declared; defined in this header
//             since it is included only from CYD_Display.ino)
//   • LVGL display draw-buffer and flush callback
//   • display_init()  — initialises LovyanGFX and registers the LVGL driver
//
// Include order (in CYD_Display.ino):
//   1. LovyanGFX.hpp
//   2. lvgl.h
//   3. "config.h"
//   4. "lv_conf.h"
//   5. "display_config.h"   <-- this file
// =============================================================================

#pragma once

#include <LovyanGFX.hpp>
#include <lvgl.h>
#include "config.h"

// =============================================================================
// ── LGFX class definition ────────────────────────────────────────────────────
// =============================================================================

/**
 * LGFX — LovyanGFX device subclass for the JC2432W328 CYD board.
 *
 * The JC2432W328 uses an ILI9341 controller wired to the ESP32 VSPI bus:
 *   MOSI=13, MISO=12, SCLK=14, CS=15, DC=2, RST=EN (handled as -1)
 * Backlight is driven by a LEDC PWM signal on GPIO27.
 *
 * We do NOT use the bus auto-configuration macros because we need precise
 * control over SPI frequency and pin assignments.
 */
class LGFX : public lgfx::LGFX_Device {
public:
    // ── Bus and panel bus members (must be class-level, not local) ──────────
    lgfx::Bus_SPI       _bus;
    lgfx::Panel_ILI9341 _panel;
    lgfx::Light_PWM     _light;

    LGFX() {
        // ── SPI bus configuration ────────────────────────────────────────────
        {
            auto cfg = _bus.config();

            cfg.spi_host   = VSPI_HOST;   // VSPI on ESP32 (pins 12/13/14)
            cfg.spi_mode   = 0;           // SPI mode 0 (CPOL=0, CPHA=0) for ILI9341
            cfg.freq_write = 40000000;    // 40 MHz write — ILI9341 supports up to 80 MHz
            cfg.freq_read  = 16000000;    // 16 MHz read  — conservative for long PCB traces
            cfg.pin_sclk   = TFT_SCLK;   // GPIO14
            cfg.pin_mosi   = TFT_MOSI;   // GPIO13
            cfg.pin_miso   = TFT_MISO;   // GPIO12
            cfg.pin_dc     = TFT_DC;     // GPIO2 — Data/Command select

            _bus.config(cfg);
            _panel.setBus(&_bus);
        }

        // ── Panel (ILI9341) configuration ────────────────────────────────────
        {
            auto cfg = _panel.config();

            cfg.pin_cs           = TFT_CS;   // GPIO15 — Chip Select
            cfg.pin_rst          = TFT_RST;  // -1   — RST tied to EN; skip software reset
            cfg.pin_busy         = -1;       // ILI9341 has no busy pin

            // Physical display dimensions
            cfg.panel_width      = 320;
            cfg.panel_height     = 240;

            // Memory offset for controllers where the GRAM window is not 0-based
            cfg.offset_x         = 0;
            cfg.offset_y         = 0;

            // Rotation offset (0-7, where 4-7 are upside down).  Adjust as needed 
            cfg.offset_rotation  = 5;

            // ILI9341-specific flags
            cfg.dummy_read_pixel = 8;   // Dummy bits before pixel read data
            cfg.dummy_read_bits  = 1;   // Dummy bits before register read data
            cfg.readable         = true;
            cfg.invert           = false;  // ILI9341 on CYD does not invert
            cfg.rgb_order        = false;  // BGR byte order (ILI9341 default)
            cfg.dlen_16bit       = false;
            cfg.bus_shared       = false;  // Dedicated SPI bus — no sharing needed

            _panel.config(cfg);
        }

        // ── Backlight (PWM) configuration ────────────────────────────────────
        {
            auto cfg = _light.config();

            cfg.pin_bl       = TFT_BL;   // GPIO27
            cfg.invert       = false;    // HIGH = on for CYD backlight driver
            cfg.freq         = BL_LEDC_FREQ_HZ;        // 5000 Hz
            cfg.pwm_channel  = BL_LEDC_CHANNEL;        // LEDC channel 0

            _light.config(cfg);
            _panel.setLight(&_light);
        }

        setPanel(&_panel);
    }
};

// =============================================================================
// ── Global LGFX instance ─────────────────────────────────────────────────────
// =============================================================================

// Defined here (not just declared) because display_config.h is only included
// once, from CYD_Display.ino.  All other files that need tft should extern it.
LGFX tft;

// =============================================================================
// ── LVGL display buffer ──────────────────────────────────────────────────────
// =============================================================================

// Draw buffer: two lines of pixels * display width = 240*20 = 4800 color entries.
// Each lv_color_t is 2 bytes (RGB565), so this costs 9.6 KB of DRAM.
// A larger buffer reduces DMA overhead but 20 lines is a good balance for ESP32.
static const uint16_t LVGL_BUF_LINES = 20;
static lv_disp_draw_buf_t draw_buf;
static lv_color_t         buf1[LV_HOR_RES_MAX * LVGL_BUF_LINES];

// =============================================================================
// ── LVGL flush callback ──────────────────────────────────────────────────────
// =============================================================================

/**
 * my_disp_flush — Copy an LVGL render tile to the physical display.
 *
 * LVGL calls this function whenever it has finished rendering a rectangular
 * region (area) into color_p.  We forward the pixel data to LovyanGFX using
 * pushImage(), then call lv_disp_flush_ready() to signal completion so LVGL
 * can reuse the draw buffer.
 *
 * @param disp     Pointer to the LVGL display driver (passed back to
 *                 lv_disp_flush_ready).
 * @param area     Bounding rectangle of the dirty region to update.
 * @param color_p  Pointer to the rendered pixel array (RGB565, row-major).
 */
static void my_disp_flush(lv_disp_drv_t *disp,
                           const lv_area_t *area,
                           lv_color_t *color_p)
{
    // Calculate width and height of the tile
    int32_t w = (area->x2 - area->x1 + 1);
    int32_t h = (area->y2 - area->y1 + 1);

    // pushImage writes the pixel buffer directly to the display GRAM window.
    // The cast to uint16_t* is valid because lv_color_t is an RGB565 struct
    // with LV_COLOR_DEPTH=16 and LV_COLOR_16_SWAP=0.
    tft.startWrite();
    tft.setAddrWindow(area->x1, area->y1, w, h);
    tft.writePixels(reinterpret_cast<lgfx::rgb565_t *>(color_p), w * h);
    tft.endWrite();

    // Notify LVGL that the flush is complete and the buffer is free
    lv_disp_flush_ready(disp);
}

// =============================================================================
// ── display_init() ───────────────────────────────────────────────────────────
// =============================================================================

/**
 * display_init — Initialise LovyanGFX hardware and register the LVGL driver.
 *
 * Call order in setup():
 *   1. ledcSetup / ledcAttachPin / ledcWrite  (backlight — done in main sketch)
 *   2. display_init()
 *   3. ui_init()
 *
 * Steps performed here:
 *   a) tft.init()           — SPI bus, reset, ILI9341 init sequence
 *   b) tft.setRotation(0)   — portrait mode (240 wide × 320 tall)
 *   c) tft.setBrightness()  — initial backlight level via LovyanGFX PWM API
 *   d) lv_init()            — initialise LVGL kernel
 *   e) lv_disp_draw_buf_init — register the draw buffer
 *   f) lv_disp_drv_register — register the display driver with the flush CB
 *   g) Fill screen with BG_COLOR for a clean start
 */
void display_init() {
    // ── LovyanGFX hardware init ───────────────────────────────────────────────
    tft.init();
    tft.setRotation(0);   // 0 = portrait (240×320); matches LV_HOR_RES_MAX=240, LV_VER_RES_MAX=320
    tft.setBrightness(BL_DUTY_DEFAULT);   // 0–255; LovyanGFX maps to LEDC duty
    tft.fillScreen(TFT_BLACK);            // Blank before LVGL draws anything

    Serial.println(F("[INFO] LovyanGFX init OK"));

    // ── LVGL kernel init ─────────────────────────────────────────────────────
    lv_init();

    // ── Draw buffer registration ──────────────────────────────────────────────
    // Single buffer mode: LVGL renders into buf1, then we flush it.
    // For double-buffered DMA, pass buf1 and a second buf2 of the same size.
    lv_disp_draw_buf_init(&draw_buf, buf1, nullptr,
                          LV_HOR_RES_MAX * LVGL_BUF_LINES);

    // ── Display driver registration ───────────────────────────────────────────
    static lv_disp_drv_t disp_drv;       // Must be static — LVGL keeps a pointer
    lv_disp_drv_init(&disp_drv);

    disp_drv.hor_res   = LV_HOR_RES_MAX;  // 240
    disp_drv.ver_res   = LV_VER_RES_MAX;  // 320
    disp_drv.flush_cb  = my_disp_flush;
    disp_drv.draw_buf  = &draw_buf;

    lv_disp_drv_register(&disp_drv);

    Serial.println(F("[INFO] LVGL display driver registered (240x320)"));
}
