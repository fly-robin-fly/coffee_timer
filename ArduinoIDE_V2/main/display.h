#pragma once
#include <stdint.h>
#include "consts.h"

namespace Display {

void setup();
void updateBattery(int percentage);
void deepSleep();
void rotateScreen(Orientation ori);
void updateTimer(int remSeconds);
void updateArc(unsigned long elapsedMs, int selSeconds);
void updateOvertime(int overSeconds);
void cycleTimerFinish();
void endTimerFinish();
void setBacklight(uint8_t level);
}