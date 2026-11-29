#pragma once

#define BAT_ADC_PIN 1
#define TFT_BL_PIN 2
#define IMU_INT_PIN GPIO_NUM_4
#define I2C_SDA_PIN 6
#define I2C_SCL_PIN 7
#define BEEPER_PIN 15

#define BAT_FULL_VOLTAGE 4.0
#define BAT_EMPTY_VOLTAGE 3.5

#define ORI_DEBOUNCE_DELAY 300
#define ORI_ENTER_THRESHOLD 0.8f  // g needed on an axis to detect a new orientation
#define ORI_HOLD_THRESHOLD 0.6f   // g needed to keep the current orientation (hysteresis)

#define HINT_BEEP_SECONDS 15      // short hint beep at this remaining time
#define ALARM_BEEP_SECONDS 30     // alarm beeps this long after 0
#define OVERTIME_MAX_SECONDS 60 // keep counting overtime up to this, then sleep

constexpr int timers[4] = { 120, 180, 240, 360 };
constexpr int beepDurations[3] = { 120, 120, 100 };
constexpr int beepFrequencies[3] = { 1500, 1000, 2000 };
constexpr int beepDelays[3] = { 800, 20, 20 };

enum class Orientation {
  SLEEP,
  DEG_0,
  DEG_90,
  DEG_180,
  DEG_270,
  UNDEFINED
};