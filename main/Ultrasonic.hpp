#pragma once
#include "head.hpp"

const int trig = 2;
const int echo = 4;

// 60ms間隔・最大約200cm(12000us)に制限して自己エコー干渉とブロッキングを抑える。
static const unsigned long ULTRASONIC_MIN_INTERVAL_MS = 60;
static const unsigned long ULTRASONIC_TIMEOUT_US = 12000;

inline int readUltrasonicDistance()
{
  unsigned long interval;

  digitalWrite(trig, LOW);
  delayMicroseconds(2);

  digitalWrite(trig, HIGH);
  delayMicroseconds(10);
  digitalWrite(trig, LOW);

  interval = pulseIn(echo, HIGH, ULTRASONIC_TIMEOUT_US);

  if (interval == 0) {
    distance_G = 255;
    return -1;
  }

  int cm = (int)((0.61 * 25 + 331.5) * interval / 10000 / 2);
  distance_G = (cm < 0) ? 255 : (cm > 254 ? 254 : (uint8_t)cm);
  return cm;
}

inline int readUltrasonicCached(bool* isFresh)
{
  static unsigned long lastReadMs = 0;
  static int cachedDist = -1;
  static bool initialized = false;

  unsigned long now = millis();
  if (!initialized || (now - lastReadMs >= ULTRASONIC_MIN_INTERVAL_MS)) {
    cachedDist = readUltrasonicDistance();
    lastReadMs = now;
    initialized = true;
    if (isFresh != nullptr) *isFresh = true;
  } else {
    if (isFresh != nullptr) *isFresh = false;
  }
  return cachedDist;
}
