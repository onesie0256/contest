#pragma once
#include "head.hpp"
#include <math.h>

class FindMount : public ModeClass
{
public:
  FindMount(){
    this->myMode = Mode::FindMount;
    MM.set(this);
  }

  void whenChanged() override{
    motors.setSpeeds(100, 100);
  }

  void execute(long startTime , long nowTime) override{
    if (nowTime - startTime >= 5000){
      motors.setSpeeds(0, 0);
      MM.changeMode(Mode::Forward);
      return;
    }

    motors.setSpeeds(100, 100);

    if (angle_G >= 12){
      MM.changeMode(Mode::Climb);
    }
  }
};

class Climb : public ModeClass
{
private:
  float sum_e = 0.0f;
  unsigned long timePrev = 0;

  float turnTo(float theta_r) {
    float u;
    float KP = 4.0f;
    float TIinv = 2.0f / 1000.0f;
    float e = theta_r - (float)yaw_G;
    unsigned long timeNow = millis();
    if (e < -180.0f) e += 360.0f;
    if (e >= 180.0f) e -= 360.0f;
    if (fabsf(e) > 45.0f) {
      u = KP * e;
    } else {
      float dt = (float)(timeNow - timePrev);
      sum_e += TIinv * e * dt;
      u = KP * (e + sum_e);
    }
    if (u > 180.0f) u = 180.0f;
    if (u < -180.0f) u = -180.0f;

    this->timePrev = timeNow;
    return u;
  }

public:
  Climb(){
    this->myMode = Mode::Climb;
    MM.set(this);
  }

  void whenChanged() override{
    motors.setSpeeds(0, 0);
    this->sum_e = 0.0f;
    this->timePrev = millis();
    tone(3, 330);
  }

  void execute(long startTime , long nowTime) override{
    if (nowTime - startTime > 300){
      noTone(3);
    }
    if (nowTime - startTime >= 5000){
      noTone(3);
      motors.setSpeeds(0, 0);
      MM.changeMode(Mode::Forward);
      return;
    }

    float diff = turnTo(-90.0f);
    motors.setSpeeds((int)(100.0f - diff), (int)(100.0f + diff));

    if ((nowTime - startTime >= 500) && (angle_G < 10)){
      noTone(3);
      MM.changeMode(Mode::Peak);
    }
  }
};

class Peak : public ModeClass
{
public:
  Peak(){
    this->myMode = Mode::Peak;
    MM.set(this);
  }

  void whenChanged() override{
    motors.setSpeeds(30, 30);
    tone(3, 330);
  }

  void execute(long startTime , long nowTime) override{
    if (nowTime - startTime > 50){
      noTone(3);
    }
    if (nowTime - startTime >= 3000){
      noTone(3);
      motors.setSpeeds(0, 0);
      MM.changeMode(Mode::Descent);
      return;
    }

    if (angle_G > 9){
      noTone(3);
      MM.changeMode(Mode::Descent);
    }
  }
};

class Descent : public ModeClass
{
private:
  float sum_e = 0.0f;
  unsigned long timePrev = 0;

  float turnTo(float theta_r) {
    float u;
    float KP = 4.0f;
    float TIinv = 2.0f / 1000.0f;
    float e = theta_r - (float)yaw_G;
    unsigned long timeNow = millis();
    if (e < -180.0f) e += 360.0f;
    if (e >= 180.0f) e -= 360.0f;
    if (fabsf(e) > 45.0f) {
      u = KP * e;
    } else {
      float dt = (float)(timeNow - timePrev);
      sum_e += TIinv * e * dt;
      u = KP * (e + sum_e);
    }
    if (u > 180.0f) u = 180.0f;
    if (u < -180.0f) u = -180.0f;

    this->timePrev = timeNow;
    return u;
  }

public:
  Descent(){
    this->myMode = Mode::Descent;
    MM.set(this);
  }

  void whenChanged() override{
    motors.setSpeeds(0, 0);
    this->sum_e = 0.0f;
    this->timePrev = millis();
    tone(3, 330);
  }

  void execute(long startTime , long nowTime) override{
    if (nowTime - startTime > 300){
      noTone(3);
    }
    if (nowTime - startTime >= 5000){
      noTone(3);
      motors.setSpeeds(0, 0);
      MM.changeMode(Mode::Forward);
      return;
    }

    float diff = turnTo(-90.0f);
    motors.setSpeeds((int)(100.0f - diff), (int)(100.0f + diff));

    if ((nowTime - startTime >= 500) && (angle_G < 10)){
      noTone(3);
      motors.setSpeeds(0, 0);
      MM.changeMode(Mode::Forward);
    }
  }
};
