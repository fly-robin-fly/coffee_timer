#include <Arduino.h>
#include "consts.h"
#include "battery.h"
#include "display.h"
#include "util.h"
#include "qmi.h"
#include <lvgl.h>
#include "beeper.h"


int remSeconds = 0;          // remaining seconds
int selSeconds = 0;          // selected  timer seconds
unsigned long lastTick = 0;  // last count tick timestamp
unsigned long timerStarted = 0;  // timestamp of the last timer (re)start
unsigned long finishedAt = 0;    // timestamp when the countdown reached 0


void setup() {
  Serial.begin(115200);
  setCpuFrequencyMhz(80);  // reducing CPU clock to 80MHz
  
  QMI::setup(); 

  // --------- go back to sleep mode ---------
  delay(200); 
  float ax, ay, az;
  if (QMI::getAccelerometer(ax, ay, az)) {
    Orientation currentOri = Util::calcOrientation(ax, ay, az);
    if (currentOri == Orientation::SLEEP) Util::deepSleep(false);
  }
  // -----------------------------------------

  Display::setup();
  Beeper::setup();
  Util::updateBattery();
}

void loop() {
  lv_timer_handler();
  delay(20);
  lv_tick_inc(20);

  float ax, ay, az;
  if (QMI::getAccelerometer(ax, ay, az)) {
    Orientation currentOri = Util::calcOrientation(ax, ay, az);
    if (Util::updateOriDebounce(currentOri)) {
      Orientation ori = Util::getDebouncedOriState();
      if (ori == Orientation::SLEEP) Util::deepSleep(true);
      remSeconds = Util::getTimerByOrientation(ori);
      selSeconds = remSeconds;
      Display::rotateScreen(ori);
      Display::updateTimer(remSeconds);
      Display::updateArc(0, selSeconds);
      lastTick = millis();
      timerStarted = lastTick;
    }
  }

  // --------- countdown ---------
  if (remSeconds > 0) {
    if (millis() - lastTick >= 1000) {
      remSeconds--;
      Display::updateTimer(remSeconds);
      lastTick = millis();
      if (remSeconds == HINT_BEEP_SECONDS && selSeconds > HINT_BEEP_SECONDS) Beeper::playHint();
      if (remSeconds == 0) finishedAt = millis();
    }
    Display::updateArc((selSeconds - remSeconds) * 1000UL + (millis() - lastTick), selSeconds);
  }

  // --------- alarm, then overtime ---------
  unsigned long overMs = 0;
  if (remSeconds == 0 && selSeconds > 0) {
    overMs = millis() - finishedAt;
    if (overMs >= OVERTIME_MAX_SECONDS * 1000UL) Util::deepSleep(true);  // before "+60" is shown
    Display::updateArc(selSeconds * 1000UL, selSeconds);
    Display::updateOvertime(overMs / 1000);
    if (overMs < ALARM_BEEP_SECONDS * 1000UL) {
      bool waitingLong = Beeper::cycleBeeper();
      if (waitingLong) Display::cycleTimerFinish();
    } else {
      Display::endTimerFinish();
    }
  }

  // --------- backlight ---------
  bool dim = selSeconds > 0
             && millis() - timerStarted >= BL_FULL_AFTER_START_MS
             && !(selSeconds > 60 && remSeconds <= BL_MINUTE_FULL_FROM_S && remSeconds >= BL_MINUTE_FULL_TO_S)  // around the switch to < 1 min
             && remSeconds > BL_FULL_BEFORE_END_S;  // last seconds, alarm and overtime stay bright
  Display::setBacklight(dim ? BL_DIM : BL_FULL);

  // No orientation detected since boot: sleep silently
  if (selSeconds == 0 && millis() >= 1000 * 30) Util::deepSleep(false);
  Battery::cycleBatteryUpdate();
}
