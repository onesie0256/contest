#include "head.hpp"

#define BUTTON_COOLTIME 1000

bool isButtonPressed()
{
  static long timePrev = 0;
  long now = millis();
  if (now - timePrev < BUTTON_COOLTIME){
    return false;
  }

  if (button.getSingleDebouncedPress()){
    timePrev = now;
    return true;
  }
  return false;
}