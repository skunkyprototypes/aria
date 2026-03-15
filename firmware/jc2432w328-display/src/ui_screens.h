// =============================================================================
// ui_screens.h — LVGL v8 UI layout for the Polverine CYD air quality display
//
// Screen layout (240×320 portrait):
//
//   ┌─────────────────────────────┐  y=0
//   │  [WiFi]  [MQTT]  [HH:MM:SS] │  Status bar (24px)
//   ├─────────────────────────────┤  y=24
//   │       AIR QUALITY           │  Section label (20px)
//   ├──────────┬──────────────────┤  y=44
//   │  PM1     │  PM2.5           │  Arc gauges — 2-column grid
//   │  (arc)   │  (arc)           │  (rows: top pair + PM10 below)
//   ├──────────┴──────────────────┤
//   │         PM10                │
//   │         (arc, centred)      │
//   ├─────────────────────────────┤  y=224
//   │  ENV                        │  Section label (20px)
//   ├────────────┬────────────────┤  y=244
//   │  Temp      │  Humidity      │  2×2 env card grid
//   ├────────────┼────────────────┤
//   │  Pressure  │  VOC           │
//   └────────────┴────────────────┘  y=320
//
// All functions are inline so this header can be included from a single .ino
// without a separate .cpp translation unit.
//
// LVGL v8 API notes:
//   • Use lv_obj_create(parent) for generic containers.
//   • Styles are applied per-object with lv_obj_set_style_*() local style setters.
//   • lv_arc_set_value() range follows lv_arc_set_range().
//   • lv_obj_align() positions relative to parent; lv_obj_align_to() relative
//     to another object.
// =============================================================================

#pragma once

#include <lvgl.h>
#include "config.h"

// =============================================================================
// ── Layout constants ─────────────────────────────────────────────────────────
// =============================================================================

static const int16_t SCREEN_W       = 240;
static const int16_t SCREEN_H       = 320;

static const int16_t STATUS_BAR_H   = 24;   // Status bar height (px)
static const int16_t SECTION_LBL_H  = 22;   // Section heading height (px)
static const int16_t ARC_SECTION_H  = 178;  // Total height for three PM arcs
static const int16_t ENV_SECTION_H  = 96;   // Total height for 2×2 env cards

// Arc gauge geometry
static const int16_t ARC_SMALL_SIZE = 90;   // Width/height for PM1 and PM2.5 arcs
static const int16_t ARC_LARGE_SIZE = 100;  // Width/height for PM10 arc

// PM arc range — 0–200 µg/m³ covers all WHO threshold categories with headroom
static const int16_t PM_ARC_MIN   =   0;
static const int16_t PM_ARC_MAX   = 200;

// Arc sweep: 220° sweep starting at 160° (bottom-left → bottom-right)
static const int16_t ARC_START_ANGLE = 135;
static const int16_t ARC_END_ANGLE   = 45;   // LVGL v8: end > start wraps at 360°

// Arc background indicator width (thinner ring behind the value arc)
static const int16_t ARC_BG_WIDTH    = 8;
static const int16_t ARC_VAL_WIDTH   = 10;

// Card geometry (env 2×2 grid, each half screen wide, equal height rows)
static const int16_t CARD_W          = 118;
static const int16_t CARD_H          = 44;
static const int16_t CARD_PAD        = 2;

// =============================================================================
// ── Widget handle storage ────────────────────────────────────────────────────
// =============================================================================

// PM arc objects — one per pollutant
static lv_obj_t *arc_pm1   = nullptr;
static lv_obj_t *arc_pm25  = nullptr;
static lv_obj_t *arc_pm10  = nullptr;

// Arc centre value labels (e.g. "12.3")
static lv_obj_t *lbl_pm1_val  = nullptr;
static lv_obj_t *lbl_pm25_val = nullptr;
static lv_obj_t *lbl_pm10_val = nullptr;

// Status bar labels
static lv_obj_t *lbl_wifi  = nullptr;
static lv_obj_t *lbl_mqtt  = nullptr;
static lv_obj_t *lbl_time  = nullptr;

// ENV card value labels
static lv_obj_t *lbl_temp  = nullptr;
static lv_obj_t *lbl_hum   = nullptr;
static lv_obj_t *lbl_pres  = nullptr;
static lv_obj_t *lbl_voc   = nullptr;

// Alert overlay (created on demand, destroyed after timeout)
static lv_obj_t *alert_box       = nullptr;
static uint32_t  alert_shown_ms  = 0;

// =============================================================================
// ── WHO color helper ─────────────────────────────────────────────────────────
// =============================================================================

/**
 * pm_color — Return the WHO 2021 threshold color for a PM concentration.
 *
 * @param value  PM concentration in µg/m³.
 * @param type   0 = PM1, 1 = PM2.5, 2 = PM10.
 * @return       lv_color_t: COLOR_GOOD / COLOR_MOD / COLOR_UNHLTHY / COLOR_HAZARD
 *               defined in config.h, matching WHO 2021 24-hour reference bands.
 */
static inline lv_color_t pm_color(float value, int type) {
    // Thresholds for each pollutant type:
    //   type 0 (PM1):  10 / 20 / 40
    //   type 1 (PM2.5): 15 / 25 / 50
    //   type 2 (PM10):  45 / 75 / 150
    float t1, t2, t3;   // good/moderate boundary, moderate/unhealthy, unhealthy/hazardous

    switch (type) {
        case 0:  t1 = 10.0f;  t2 = 20.0f;  t3 = 40.0f;  break;   // PM1  (approximate)
        case 1:  t1 = 15.0f;  t2 = 25.0f;  t3 = 50.0f;  break;   // PM2.5
        case 2:  t1 = 45.0f;  t2 = 75.0f;  t3 = 150.0f; break;   // PM10
        default: t1 = 15.0f;  t2 = 25.0f;  t3 = 50.0f;  break;   // fallback PM2.5
    }

    if (value < t1) return COLOR_GOOD;
    if (value < t2) return COLOR_MOD;
    if (value < t3) return COLOR_UNHLTHY;
    return COLOR_HAZARD;
}

// =============================================================================
// ── Internal style helpers ───────────────────────────────────────────────────
// =============================================================================

/**
 * style_dark_bg — Apply the dark background style to any lv_obj.
 * Used for the screen root, section containers, and env cards.
 */
static inline void style_dark_bg(lv_obj_t *obj) {
    lv_obj_set_style_bg_color(obj,  BG_COLOR,    LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(obj,    LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(obj, 0,         LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(obj,   0,            LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(obj,    0,            LV_PART_MAIN | LV_STATE_DEFAULT);
}

/**
 * style_card_bg — Apply the slightly lighter card background.
 * Used for ENV metric cards so they stand out from the screen background.
 */
static inline void style_card_bg(lv_obj_t *obj) {
    lv_obj_set_style_bg_color(obj,  CARD_BG_COLOR, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(obj,    LV_OPA_COVER,  LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(obj, 1,           LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(obj, lv_color_hex(0x30363D),
                                   LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(obj,    6,              LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(obj,   4,              LV_PART_MAIN | LV_STATE_DEFAULT);
}

// =============================================================================
// ── Arc gauge builder ────────────────────────────────────────────────────────
// =============================================================================

/**
 * make_pm_arc — Create one PM arc gauge with a centred value label.
 *
 * @param parent     Parent lv_obj to attach to.
 * @param size       Width and height of the arc widget (square bounding box).
 * @param name       Short name string displayed below the arc (e.g. "PM2.5").
 * @param unit       Unit string (e.g. "µg").
 * @param out_arc    Output: pointer to the created arc object.
 * @param out_lbl    Output: pointer to the centre value label.
 */
static inline void make_pm_arc(lv_obj_t *parent,
                                int16_t   size,
                                const char *name,
                                lv_obj_t **out_arc,
                                lv_obj_t **out_lbl)
{
    // ── Arc widget ────────────────────────────────────────────────────────────
    lv_obj_t *arc = lv_arc_create(parent);
    lv_obj_set_size(arc, size, size);

    // Range and initial value
    lv_arc_set_range(arc, PM_ARC_MIN, PM_ARC_MAX);
    lv_arc_set_value(arc, 0);

    // Sweep angles: 135° → 45° (220° sweep, bottom-to-bottom clockwise)
    lv_arc_set_bg_angles(arc, ARC_START_ANGLE, ARC_END_ANGLE);
    lv_arc_set_angles(arc,    ARC_START_ANGLE, ARC_END_ANGLE);

    // Remove the interactive knob — this is a display-only gauge
    lv_obj_remove_style(arc, nullptr, LV_PART_KNOB);
    lv_obj_clear_flag(arc, LV_OBJ_FLAG_CLICKABLE);

    // Background (unfilled) ring style
    lv_obj_set_style_arc_width(arc, ARC_BG_WIDTH,
                                LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_arc_color(arc, lv_color_hex(0x21262D),
                                LV_PART_MAIN | LV_STATE_DEFAULT);

    // Value (filled) ring style — color updated by ui_update_pm()
    lv_obj_set_style_arc_width(arc, ARC_VAL_WIDTH,
                                LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_arc_color(arc, COLOR_GOOD,
                                LV_PART_INDICATOR | LV_STATE_DEFAULT);

    // Transparent background for the arc widget itself
    lv_obj_set_style_bg_opa(arc, LV_OPA_TRANSP,
                             LV_PART_MAIN | LV_STATE_DEFAULT);

    // ── Centre value label ────────────────────────────────────────────────────
    lv_obj_t *val_lbl = lv_label_create(arc);
    lv_obj_set_style_text_font(val_lbl, &lv_font_montserrat_18,
                                LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(val_lbl, TEXT_PRIMARY,
                                 LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text(val_lbl, "--");
    lv_obj_align(val_lbl, LV_ALIGN_CENTER, 0, -6);

    // ── Pollutant name label (below value) ────────────────────────────────────
    lv_obj_t *name_lbl = lv_label_create(arc);
    lv_obj_set_style_text_font(name_lbl, &lv_font_montserrat_12,
                                LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(name_lbl, TEXT_SECONDARY,
                                 LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text(name_lbl, name);
    lv_obj_align(name_lbl, LV_ALIGN_CENTER, 0, 10);

    *out_arc = arc;
    *out_lbl = val_lbl;
}

// =============================================================================
// ── ENV card builder ─────────────────────────────────────────────────────────
// =============================================================================

/**
 * make_env_card — Create a small metric card for an ENV reading.
 *
 * Layout inside card (CARD_W × CARD_H):
 *   Top:    value label (white, montserrat_18)
 *   Bottom: name + unit label (gray, montserrat_12)
 *
 * @param parent    Parent container.
 * @param x, y      Position relative to parent (top-left corner of card).
 * @param name      Metric name, e.g. "Temp".
 * @param unit      Unit string, e.g. "°C".
 * @param out_lbl   Output: pointer to the value label for later updates.
 */
static inline void make_env_card(lv_obj_t *parent,
                                  int16_t x, int16_t y,
                                  const char *name,
                                  const char *unit,
                                  lv_obj_t **out_lbl)
{
    // Card container
    lv_obj_t *card = lv_obj_create(parent);
    lv_obj_set_size(card, CARD_W, CARD_H);
    lv_obj_set_pos(card, x, y);
    style_card_bg(card);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);

    // Value label (top, large text)
    lv_obj_t *val = lv_label_create(card);
    lv_obj_set_style_text_font(val, &lv_font_montserrat_18,
                                LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(val, TEXT_PRIMARY,
                                 LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text(val, "--");
    lv_obj_align(val, LV_ALIGN_TOP_LEFT, 0, 0);

    // Name + unit label (bottom-left, small text)
    lv_obj_t *name_lbl = lv_label_create(card);
    lv_obj_set_style_text_font(name_lbl, &lv_font_montserrat_12,
                                LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(name_lbl, TEXT_SECONDARY,
                                 LV_PART_MAIN | LV_STATE_DEFAULT);

    // Build "Name (unit)" string on the stack — max 24 chars is plenty
    char name_buf[24];
    snprintf(name_buf, sizeof(name_buf), "%s (%s)", name, unit);
    lv_label_set_text(name_lbl, name_buf);
    lv_obj_align(name_lbl, LV_ALIGN_BOTTOM_LEFT, 0, 0);

    *out_lbl = val;
}

// =============================================================================
// ── ui_init() ────────────────────────────────────────────────────────────────
// =============================================================================

/**
 * ui_init — Build the full widget tree.
 *
 * Must be called once, after display_init(), before the main loop starts.
 * Creates:
 *   • Status bar across the top
 *   • "AIR QUALITY" section header
 *   • Three PM arc gauges (PM1 + PM2.5 side by side, PM10 centred below)
 *   • "ENV" section header
 *   • 2×2 grid of ENV metric cards (Temp, Humidity, Pressure, VOC)
 */
void ui_init() {
    // ── Root screen ───────────────────────────────────────────────────────────
    lv_obj_t *scr = lv_scr_act();
    style_dark_bg(scr);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    // ── Status bar ────────────────────────────────────────────────────────────
    lv_obj_t *status_bar = lv_obj_create(scr);
    lv_obj_set_size(status_bar, SCREEN_W, STATUS_BAR_H);
    lv_obj_set_pos(status_bar, 0, 0);
    lv_obj_set_style_bg_color(status_bar, lv_color_hex(0x010409),
                               LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(status_bar, LV_OPA_COVER,
                             LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(status_bar, 0,
                                   LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(status_bar, LV_BORDER_SIDE_BOTTOM,
                                  LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(status_bar, lv_color_hex(0x30363D),
                                   LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(status_bar, 1,
                                   LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(status_bar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(status_bar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(status_bar, LV_OBJ_FLAG_SCROLLABLE);

    // WiFi status label (left)
    lbl_wifi = lv_label_create(status_bar);
    lv_obj_set_style_text_font(lbl_wifi, &lv_font_montserrat_12,
                                LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(lbl_wifi, TEXT_SECONDARY,
                                 LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text(lbl_wifi, "WiFi: --");
    lv_obj_align(lbl_wifi, LV_ALIGN_LEFT_MID, 4, 0);

    // MQTT status label (centre)
    lbl_mqtt = lv_label_create(status_bar);
    lv_obj_set_style_text_font(lbl_mqtt, &lv_font_montserrat_12,
                                LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(lbl_mqtt, TEXT_SECONDARY,
                                 LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text(lbl_mqtt, "MQTT: --");
    lv_obj_align(lbl_mqtt, LV_ALIGN_CENTER, 0, 0);

    // Timestamp label (right)
    lbl_time = lv_label_create(status_bar);
    lv_obj_set_style_text_font(lbl_time, &lv_font_montserrat_12,
                                LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(lbl_time, TEXT_SECONDARY,
                                 LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text(lbl_time, "--:--:--");
    lv_obj_align(lbl_time, LV_ALIGN_RIGHT_MID, -4, 0);

    // ── "AIR QUALITY" section header ──────────────────────────────────────────
    int16_t y_cursor = STATUS_BAR_H;

    lv_obj_t *hdr_aq = lv_label_create(scr);
    lv_obj_set_style_text_font(hdr_aq, &lv_font_montserrat_14,
                                LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(hdr_aq, TEXT_SECONDARY,
                                 LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text(hdr_aq, "AIR QUALITY");
    lv_obj_set_pos(hdr_aq, 0, y_cursor + 3);
    lv_obj_set_width(hdr_aq, SCREEN_W);
    lv_obj_set_style_text_align(hdr_aq, LV_TEXT_ALIGN_CENTER,
                                 LV_PART_MAIN | LV_STATE_DEFAULT);

    y_cursor += SECTION_LBL_H;

    // ── PM arc container ──────────────────────────────────────────────────────
    // PM1 + PM2.5 in a top row; PM10 centred in a second row.
    lv_obj_t *arc_container = lv_obj_create(scr);
    lv_obj_set_size(arc_container, SCREEN_W, ARC_SECTION_H);
    lv_obj_set_pos(arc_container, 0, y_cursor);
    style_dark_bg(arc_container);
    lv_obj_clear_flag(arc_container, LV_OBJ_FLAG_SCROLLABLE);

    // PM1 arc (top-left)
    make_pm_arc(arc_container, ARC_SMALL_SIZE, "PM1",  &arc_pm1,  &lbl_pm1_val);
    lv_obj_set_pos(arc_pm1, 8, 4);

    // PM2.5 arc (top-right)
    make_pm_arc(arc_container, ARC_SMALL_SIZE, "PM2.5", &arc_pm25, &lbl_pm25_val);
    lv_obj_set_pos(arc_pm25, SCREEN_W / 2 + 8, 4);

    // PM10 arc (bottom, centred)
    make_pm_arc(arc_container, ARC_LARGE_SIZE, "PM10", &arc_pm10, &lbl_pm10_val);
    lv_obj_align(arc_pm10, LV_ALIGN_BOTTOM_MID, 0, -4);

    y_cursor += ARC_SECTION_H;

    // ── "ENV" section header ──────────────────────────────────────────────────
    lv_obj_t *hdr_env = lv_label_create(scr);
    lv_obj_set_style_text_font(hdr_env, &lv_font_montserrat_14,
                                LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(hdr_env, TEXT_SECONDARY,
                                 LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text(hdr_env, "ENVIRONMENT");
    lv_obj_set_pos(hdr_env, 0, y_cursor + 2);
    lv_obj_set_width(hdr_env, SCREEN_W);
    lv_obj_set_style_text_align(hdr_env, LV_TEXT_ALIGN_CENTER,
                                 LV_PART_MAIN | LV_STATE_DEFAULT);

    y_cursor += SECTION_LBL_H/2;

    // ── ENV card container (2×2 grid) ─────────────────────────────────────────
    lv_obj_t *env_container = lv_obj_create(scr);
    lv_obj_set_size(env_container, SCREEN_W, ENV_SECTION_H);
    lv_obj_set_pos(env_container, 0, y_cursor);
    style_dark_bg(env_container);
    lv_obj_clear_flag(env_container, LV_OBJ_FLAG_SCROLLABLE);

    // Card positions within env_container (2 columns × 2 rows)
    // Column offsets: left=2, right=SCREEN_W/2+1
    // Row offsets: top=2, bottom=CARD_H+CARD_PAD*2
    int16_t col_left  = 2;
    int16_t col_right = SCREEN_W / 2 + 1;
    int16_t row_top   = 2;
    int16_t row_bot   = CARD_H + CARD_PAD * 2 + 2;

    make_env_card(env_container, col_left,  row_top, "Temp",     "\xc2\xb0\x43",  &lbl_temp);
    make_env_card(env_container, col_right, row_top, "Humidity", "%",             &lbl_hum);
    make_env_card(env_container, col_left,  row_bot, "Pressure", "hPa",           &lbl_pres);
    make_env_card(env_container, col_right, row_bot, "VOC IAQ",  "0-500",         &lbl_voc);

    Serial.println(F("[INFO] UI: widget tree built"));
}

// =============================================================================
// ── ui_update_pm() ───────────────────────────────────────────────────────────
// =============================================================================

/**
 * ui_update_pm — Refresh all three PM arc gauges with new sensor values.
 *
 * Called from mqttCallback() when a polverine/sensors/pm message arrives.
 * Negative values indicate a null JSON field (sensor read failure); in that
 * case the arc is left at its current position and the label shows "--".
 *
 * @param pm1    PM1.0 µg/m³, or negative if unavailable.
 * @param pm2_5  PM2.5 µg/m³, or negative if unavailable.
 * @param pm10   PM10  µg/m³, or negative if unavailable.
 */
void ui_update_pm(float pm1, float pm2_5, float pm10) {
    char buf[12];

    // ── PM1 ──────────────────────────────────────────────────────────────────
    if (pm1 >= 0.0f && arc_pm1 != nullptr) {
        // Clamp to arc range for the visual gauge — label shows true reading
        int16_t clamped = (int16_t)min((float)PM_ARC_MAX, pm1);
        lv_arc_set_value(arc_pm1, clamped);
        lv_color_t col = pm_color(pm1, 0);
        lv_obj_set_style_arc_color(arc_pm1, col,
                                    LV_PART_INDICATOR | LV_STATE_DEFAULT);
        snprintf(buf, sizeof(buf), "%.1f", pm1);
        lv_label_set_text(lbl_pm1_val, buf);
        lv_obj_set_style_text_color(lbl_pm1_val, col,
                                     LV_PART_MAIN | LV_STATE_DEFAULT);
    } else if (lbl_pm1_val != nullptr) {
        lv_label_set_text(lbl_pm1_val, "--");
    }

    // ── PM2.5 ─────────────────────────────────────────────────────────────────
    if (pm2_5 >= 0.0f && arc_pm25 != nullptr) {
        int16_t clamped = (int16_t)min((float)PM_ARC_MAX, pm2_5);
        lv_arc_set_value(arc_pm25, clamped);
        lv_color_t col = pm_color(pm2_5, 1);
        lv_obj_set_style_arc_color(arc_pm25, col,
                                    LV_PART_INDICATOR | LV_STATE_DEFAULT);
        snprintf(buf, sizeof(buf), "%.1f", pm2_5);
        lv_label_set_text(lbl_pm25_val, buf);
        lv_obj_set_style_text_color(lbl_pm25_val, col,
                                     LV_PART_MAIN | LV_STATE_DEFAULT);
    } else if (lbl_pm25_val != nullptr) {
        lv_label_set_text(lbl_pm25_val, "--");
    }

    // ── PM10 ──────────────────────────────────────────────────────────────────
    if (pm10 >= 0.0f && arc_pm10 != nullptr) {
        int16_t clamped = (int16_t)min((float)PM_ARC_MAX, pm10);
        lv_arc_set_value(arc_pm10, clamped);
        lv_color_t col = pm_color(pm10, 2);
        lv_obj_set_style_arc_color(arc_pm10, col,
                                    LV_PART_INDICATOR | LV_STATE_DEFAULT);
        snprintf(buf, sizeof(buf), "%.1f", pm10);
        lv_label_set_text(lbl_pm10_val, buf);
        lv_obj_set_style_text_color(lbl_pm10_val, col,
                                     LV_PART_MAIN | LV_STATE_DEFAULT);
    } else if (lbl_pm10_val != nullptr) {
        lv_label_set_text(lbl_pm10_val, "--");
    }
}

// =============================================================================
// ── ui_update_env() ──────────────────────────────────────────────────────────
// =============================================================================

/**
 * ui_update_env — Refresh all four ENV metric cards with new sensor values.
 *
 * Called from mqttCallback() when a polverine/sensors/env message arrives.
 * Negative values indicate a null JSON field; the card shows "--".
 *
 * @param temp   Temperature °C, or negative if unavailable.
 * @param hum    Relative humidity %, or negative if unavailable.
 * @param pres   Barometric pressure hPa, or negative if unavailable.
 * @param voc    VOC IAQ index 0–500, or negative if unavailable.
 */
void ui_update_env(float temp, float hum, float pres, float voc) {
    char buf[16];

    if (lbl_temp != nullptr) {
        if (temp > -99.0f) {
            snprintf(buf, sizeof(buf), "%.1f", temp);
        } else {
            snprintf(buf, sizeof(buf), "--");
        }
        lv_label_set_text(lbl_temp, buf);
    }

    if (lbl_hum != nullptr) {
        if (hum >= 0.0f) {
            snprintf(buf, sizeof(buf), "%.1f", hum);
        } else {
            snprintf(buf, sizeof(buf), "--");
        }
        lv_label_set_text(lbl_hum, buf);
    }

    if (lbl_pres != nullptr) {
        if (pres > 0.0f) {
            snprintf(buf, sizeof(buf), "%.0f", pres);
        } else {
            snprintf(buf, sizeof(buf), "--");
        }
        lv_label_set_text(lbl_pres, buf);
    }

    if (lbl_voc != nullptr) {
        if (voc >= 0.0f) {
            snprintf(buf, sizeof(buf), "%.0f", voc);
        } else {
            snprintf(buf, sizeof(buf), "--");
        }
        lv_label_set_text(lbl_voc, buf);
    }
}

// =============================================================================
// ── ui_update_status() ───────────────────────────────────────────────────────
// =============================================================================

/**
 * ui_update_status — Update the status bar connectivity indicators and clock.
 *
 * Called every loop iteration from the main sketch.
 *
 * @param wifi_ok  true if WiFi.status() == WL_CONNECTED.
 * @param mqtt_ok  true if mqttClient.connected().
 * @param ts       ISO 8601 timestamp string (e.g. "2026-02-23T14:05:01Z").
 *                 Only the time portion (characters 11–18) is displayed to
 *                 save horizontal space.
 */
void ui_update_status(bool wifi_ok, bool mqtt_ok, const char *ts) {
    // WiFi indicator: green "WiFi" or red "NoWiFi"
    if (lbl_wifi != nullptr) {
        if (wifi_ok) {
            lv_label_set_text(lbl_wifi, "WiFi");
            lv_obj_set_style_text_color(lbl_wifi, COLOR_GOOD,
                                         LV_PART_MAIN | LV_STATE_DEFAULT);
        } else {
            lv_label_set_text(lbl_wifi, "NoWiFi");
            lv_obj_set_style_text_color(lbl_wifi, COLOR_HAZARD,
                                         LV_PART_MAIN | LV_STATE_DEFAULT);
        }
    }

    // MQTT indicator: green "MQTT" or orange "NoMQTT"
    if (lbl_mqtt != nullptr) {
        if (mqtt_ok) {
            lv_label_set_text(lbl_mqtt, "MQTT");
            lv_obj_set_style_text_color(lbl_mqtt, COLOR_GOOD,
                                         LV_PART_MAIN | LV_STATE_DEFAULT);
        } else {
            lv_label_set_text(lbl_mqtt, "NoMQTT");
            lv_obj_set_style_text_color(lbl_mqtt, COLOR_UNHLTHY,
                                         LV_PART_MAIN | LV_STATE_DEFAULT);
        }
    }

    // Timestamp: extract HH:MM:SS from ISO 8601 (offset 11, length 8)
    // If the timestamp looks like a valid ISO 8601 string, slice the time part.
    if (lbl_time != nullptr && ts != nullptr) {
        size_t tlen = strlen(ts);
        if (tlen >= 19) {
            // "YYYY-MM-DDTHH:MM:SSZ" — extract chars 11..18
            char time_buf[10];
            strncpy(time_buf, ts + 11, 8);
            time_buf[8] = '\0';
            lv_label_set_text(lbl_time, time_buf);
        } else {
            lv_label_set_text(lbl_time, ts);
        }
        lv_obj_set_style_text_color(lbl_time, TEXT_SECONDARY,
                                     LV_PART_MAIN | LV_STATE_DEFAULT);
    }

    // Auto-dismiss alert overlay if it has been on screen long enough
    if (alert_box != nullptr) {
        uint32_t now = millis();
        if (now - alert_shown_ms >= ALERT_DISPLAY_MS) {
            lv_obj_del(alert_box);
            alert_box = nullptr;
        }
    }
}

// =============================================================================
// ── ui_show_alert() ──────────────────────────────────────────────────────────
// =============================================================================

/**
 * ui_show_alert — Display an alert banner overlay.
 *
 * Called from mqttCallback() when a polverine/alerts/pm message arrives.
 * Creates a modal-style banner at the bottom of the screen showing the alert
 * level and message text.  The banner auto-dismisses after ALERT_DISPLAY_MS
 * milliseconds (checked by ui_update_status() in the main loop).
 *
 * Only one alert is shown at a time; a new alert replaces the previous one.
 *
 * @param level  Alert level string: "moderate", "unhealthy", or "hazardous".
 * @param msg    Human-readable message, e.g. "PM2.5 exceeds 50 µg/m³".
 */
void ui_show_alert(const char *level, const char *msg) {
    // Delete any existing alert overlay before creating a new one
    if (alert_box != nullptr) {
        lv_obj_del(alert_box);
        alert_box = nullptr;
    }

    // Determine alert color from level string
    lv_color_t alert_color = COLOR_MOD;   // default: moderate (yellow)
    if (level != nullptr) {
        if (strstr(level, "hazard") != nullptr ||
            strstr(level, "Hazard") != nullptr) {
            alert_color = COLOR_HAZARD;
        } else if (strstr(level, "unhealthy") != nullptr ||
                   strstr(level, "Unhealthy") != nullptr) {
            alert_color = COLOR_UNHLTHY;
        }
    }

    // Create alert banner: a dark box pinned to the bottom of the screen
    lv_obj_t *box = lv_obj_create(lv_scr_act());
    lv_obj_set_size(box, SCREEN_W - 8, 56);
    lv_obj_align(box, LV_ALIGN_BOTTOM_MID, 0, -4);

    lv_obj_set_style_bg_color(box, lv_color_hex(0x1C1C1E),
                               LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(box, LV_OPA_COVER,
                             LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(box, alert_color,
                                   LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(box, 2,
                                   LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(box, 6,
                             LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(box, 6,
                              LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);

    // Alert level label (top line, coloured)
    lv_obj_t *level_lbl = lv_label_create(box);
    lv_obj_set_style_text_font(level_lbl, &lv_font_montserrat_14,
                                LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(level_lbl, alert_color,
                                 LV_PART_MAIN | LV_STATE_DEFAULT);

    // Capitalise the level string for display
    char level_buf[24] = "ALERT";
    if (level != nullptr && strlen(level) > 0) {
        snprintf(level_buf, sizeof(level_buf), "! %s", level);
        // Uppercase first char
        if (level_buf[2] >= 'a' && level_buf[2] <= 'z') {
            level_buf[2] = (char)(level_buf[2] - 32);
        }
    }
    lv_label_set_text(level_lbl, level_buf);
    lv_obj_align(level_lbl, LV_ALIGN_TOP_LEFT, 0, 0);

    // Alert message label (second line, white, long-mode scroll or wrap)
    lv_obj_t *msg_lbl = lv_label_create(box);
    lv_obj_set_style_text_font(msg_lbl, &lv_font_montserrat_12,
                                LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(msg_lbl, TEXT_PRIMARY,
                                 LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_long_mode(msg_lbl, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_width(msg_lbl, SCREEN_W - 24);
    lv_label_set_text(msg_lbl, (msg != nullptr && strlen(msg) > 0) ? msg : "Air quality alert");
    lv_obj_align(msg_lbl, LV_ALIGN_BOTTOM_LEFT, 0, 0);

    alert_box      = box;
    alert_shown_ms = millis();

    Serial.printf("[UI] Alert displayed: level=%s\n", level ? level : "?");
}
