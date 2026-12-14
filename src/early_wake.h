#pragma once
#include <Arduino.h>

// State of the wake pin (GPIO16), sampled as early as user code can run.
// The wake circuit only signals with a pulse, so reading late loses it.
static bool wake_pin_low_early = false;
static uint32_t wake_pin_read_us = 0;

// Weak hook of the ESP8266 Arduino core: called from user_init(), right after
// the GPIO setup and long before setup() or any ESPHome component.
void initVariant() {
  pinMode(16, INPUT);
  wake_pin_low_early = (digitalRead(16) == LOW);
  wake_pin_read_us = micros();
}
