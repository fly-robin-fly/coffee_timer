#include "display.h"
#include "consts.h"
#include <lvgl.h>
#include <Wire.h>
#include <TFT_eSPI.h>  // By Bodmer V2.5.43
#include "src/ui.h"    // SquareLine Studio generated header


TFT_eSPI tft = TFT_eSPI();

static lv_disp_draw_buf_t draw_buf;
static lv_color_t buf[240 * 20];
lv_disp_drv_t disp_drv;
bool displayInitialized = false;

#define ARC_GREEN 0x33cc33
#define ARC_ORANGE 0xff9933
#define ARC_RED 0xf55442
#define ARC_DARK_RED 0x4d0000

static lv_color_t countdownColor;  // theme text color, restored after overtime
static uint8_t backlightLevel = BL_FULL;

void disp_flush(lv_disp_drv_t *disp, const lv_area_t *area, lv_color_t *color_p) {
  uint32_t w = (area->x2 - area->x1 + 1);
  uint32_t h = (area->y2 - area->y1 + 1);
  tft.startWrite();
  tft.setAddrWindow(area->x1, area->y1, w, h);
  tft.pushColors((uint16_t *)&color_p->full, w * h, false);
  tft.endWrite();
  lv_disp_flush_ready(disp);
}


void Display::setup() {
  pinMode(TFT_BL_PIN, OUTPUT);
  digitalWrite(TFT_BL_PIN, HIGH);
  // Initialize TFT
  tft.begin();
  tft.setRotation(0);  // Let LVGL handle software rotation
  ledcAttach(TFT_BL_PIN, 5000, 8);  // PWM backlight, replaces the plain HIGH from above
  ledcWrite(TFT_BL_PIN, BL_FULL);
  backlightLevel = BL_FULL;

  // Initialize LVGL
  lv_init();
  lv_disp_draw_buf_init(&draw_buf, buf, NULL, 240 * 20);
  lv_disp_drv_init(&disp_drv);
  disp_drv.hor_res = 240;
  disp_drv.ver_res = 240;
  disp_drv.flush_cb = disp_flush;
  disp_drv.draw_buf = &draw_buf;

  lv_disp_drv_register(&disp_drv);

  ui_init();
  lv_arc_set_range(ui_Arc1, 0, 1000);  // finer steps for a smooth progress arc
  countdownColor = lv_obj_get_style_text_color(ui_Countdown, LV_PART_MAIN);
  displayInitialized = true;
}


void Display::updateBattery(int percentage) {
  lv_label_set_text_fmt(ui_BatteryLabel, "%d%%", percentage);
  lv_bar_set_value(ui_Battery, percentage, LV_ANIM_OFF);
  if (percentage > 30) {
    lv_obj_set_style_bg_color(ui_Battery, lv_color_hex(0x66ff33), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(ui_Battery, lv_color_hex(0x134d00), LV_PART_MAIN);
  } else if (percentage > 20) {
    lv_obj_set_style_bg_color(ui_Battery, lv_color_hex(0xffff00), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(ui_Battery, lv_color_hex(0x4d4d00), LV_PART_MAIN);
  } else if (percentage > 10) {
    lv_obj_set_style_bg_color(ui_Battery, lv_color_hex(0xff9933), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(ui_Battery, lv_color_hex(0x994d00), LV_PART_MAIN);
  } else {
    lv_obj_set_style_bg_color(ui_Battery, lv_color_hex(0xff0000), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(ui_Battery, lv_color_hex(0x800000), LV_PART_MAIN);
  }
}

void Display::deepSleep() {
  // Not started yet (early re-sleep after wake): panel is still asleep from last time
  if (!displayInitialized) return;
  ledcDetach(TFT_BL_PIN);
  pinMode(TFT_BL_PIN, OUTPUT);
  digitalWrite(TFT_BL_PIN, LOW);
  // Send GC9A01 Sleep In command
  tft.writecommand(0x10); 
  delay(120); // Required transition delay for the controller to power down
}

// Arc / overtime state, reset whenever a new timer starts
static int arcValue = -1;
static uint16_t arcColor = 0;
static bool overtimeActive = false;
static int overtimeShown = -1;
unsigned long lastFinishChange = 0;
bool finishColorDark = false;

static void setArcColor(lv_color_t c) {
  if (c.full == arcColor) return;
  lv_obj_set_style_arc_color(ui_Arc1, c, LV_PART_INDICATOR);
  arcColor = c.full;
}

static void resetTimerStyle() {
  arcValue = -1;
  arcColor = 0;
  setArcColor(lv_color_hex(ARC_GREEN));
  lv_obj_set_style_text_color(ui_Countdown, countdownColor, LV_PART_MAIN);
  overtimeActive = false;
  overtimeShown = -1;
  finishColorDark = false;
}

void Display::rotateScreen(Orientation ori) {
  switch (ori) {
    case Orientation::DEG_0: tft.setRotation(0); break;
    case Orientation::DEG_90: tft.setRotation(1); break;
    case Orientation::DEG_180: tft.setRotation(2); break;
    case Orientation::DEG_270: tft.setRotation(3); break;
    default: tft.setRotation(0);
  }
  resetTimerStyle();
  lv_obj_invalidate(lv_scr_act());
}

// Countdown font depends on the remaining time: MM:SS, then seconds only, then a single digit
static const lv_font_t *countdownFont = NULL;

static void setCountdownFont(const lv_font_t *font) {
  if (countdownFont == font) return;
  lv_obj_set_style_text_font(ui_Countdown, font, LV_PART_MAIN | LV_STATE_DEFAULT);
  countdownFont = font;
}

// MM:SS above 60 s, then seconds only, then a single digit
static void showTime(int secs) {
  if (secs > 60) {
    setCountdownFont(&ui_font_DynaPuff_54);
    lv_label_set_text_fmt(ui_Countdown, "%02d:%02d", secs / 60, secs % 60);
  } else if (secs >= 10) {  // 60 is shown as "60", not "01:00"
    setCountdownFont(&ui_font_DynaPuff_110);
    lv_label_set_text_fmt(ui_Countdown, "%d", secs);
  } else {
    setCountdownFont(&ui_font_DynaPuff_170);
    lv_label_set_text_fmt(ui_Countdown, "%d", secs);
  }
}

void Display::updateTimer(int remSeconds) {
  showTime(remSeconds);
}

void Display::updateArc(unsigned long elapsedMs, int selSeconds) {
  if (selSeconds <= 0) return;
  unsigned long total = selSeconds * 1000UL;
  if (elapsedMs > total) elapsedMs = total;
  int value = elapsedMs * 1000UL / total;
  if (value == arcValue) return;
  arcValue = value;
  lv_arc_set_value(ui_Arc1, value);
  // green -> orange over the first half, orange -> red over the second
  lv_color_t c = value < 500
    ? lv_color_mix(lv_color_hex(ARC_ORANGE), lv_color_hex(ARC_GREEN), value * 255 / 500)
    : lv_color_mix(lv_color_hex(ARC_RED), lv_color_hex(ARC_ORANGE), (value - 500) * 255 / 500);
  setArcColor(c);
}

// Counts up after 0 in red as "+N", always in the 110 font (the only one with "+";
// "+N" in the 170 font would not fit inside the arc). N stays below 60.
void Display::updateOvertime(int overSeconds) {
  if (!overtimeActive) {
    lv_obj_set_style_text_color(ui_Countdown, lv_color_hex(ARC_RED), LV_PART_MAIN);
    setCountdownFont(&ui_font_DynaPuff_110);
    overtimeActive = true;
  }
  if (overSeconds == overtimeShown) return;
  overtimeShown = overSeconds;
  lv_label_set_text_fmt(ui_Countdown, "+%d", overSeconds);
}

void Display::cycleTimerFinish() {
  if (millis() - lastFinishChange >= 800) {
    finishColorDark = !finishColorDark;
    setArcColor(lv_color_hex(finishColorDark ? ARC_DARK_RED : ARC_RED));
    lastFinishChange = millis();
  }
}

// Alarm over: leave the arc steady red
void Display::endTimerFinish() {
  finishColorDark = false;
  setArcColor(lv_color_hex(ARC_RED));
}

void Display::setBacklight(uint8_t level) {
  if (!displayInitialized || level == backlightLevel) return;
  ledcFade(TFT_BL_PIN, backlightLevel, level, BL_FADE_MS);
  backlightLevel = level;
}
