#pragma once
#include "head.hpp"

class Reset : public ModeClass
{
private:
static constexpr long coolTime = 1000;
public:
  Reset(){
    this->myMode = Mode::Reset;
    MM.set(this);
  }

  void whenChanged() override{
    motors.setSpeeds(0, 0);
    tone(3,600);
    motors.setSpeeds(0, 0);
  }

  void execute(long startTime , long nowTime){
    if (nowTime-startTime <= coolTime){
      return;
    }

    noTone(3);

    switch(color_G){
      case (uint8_t)(Color::Yellow) : {
        MM.changeModeForce(Mode::Mode0_A);
        tone(3,440);
        delay(200);
        noTone(3);
        delay(200);
        tone(3,440);
        delay(1000);
        noTone(3);
        break;
      }

      case (uint8_t)(Color::Green) : {
        MM.changeModeForce(Mode::Mode0_B);
        tone(3,440);
        delay(1000);
        noTone(3);
        delay(200);
        tone(3,440);
        delay(200);
        noTone(3);
        break;
      }
      
      default : break;
    }
  }
};
