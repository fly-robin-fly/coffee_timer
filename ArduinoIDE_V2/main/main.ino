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
unsigned long startedBeeping = 0;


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
    }
  }

  // --------- countdown ---------
  if (remSeconds > 0) {
    if (millis() - lastTick >= 1000) {
      remSeconds--;
      Display::updateTimer(remSeconds);
      lastTick = millis();
      if (remSeconds == 0) startedBeeping = millis();
    }
    Display::updateArc((selSeconds - remSeconds) * 1000UL + (millis() - lastTick), selSeconds);
  }

  // --------- alarm ---------
  if (remSeconds == 0 && selSeconds > 0) {
    Display::updateArc(selSeconds * 1000UL, selSeconds);
    bool waitingLong = Beeper::cycleBeeper();
    if (waitingLong) Display::cycleTimerFinish();
    if (millis() - startedBeeping >= 1000 * 30) Util::deepSleep(true);
  }

  // No orientation detected since boot: sleep silently
  if (selSeconds == 0 && millis() >= 1000 * 30) Util::deepSleep(false);
  Battery::cycleBatteryUpdate();
}
