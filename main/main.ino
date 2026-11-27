#include <Wire.h>
#include <ZumoMotors.h>
#include <Pushbutton.h>
#include "head.hpp"
#include "Ultrasonic.hpp"
#include "TestClass.hpp"
#include "PacketType.h"
#include "ResetClass.hpp"


/* _Gが付いてるこれらの変数の内容がprocessingに送られる! */
Mode mode_G = Mode::Mode0_A;
uint8_t r_G = 0;
uint8_t g_G = 0;
uint8_t b_G = 0;
uint8_t color_G = 0;
uint8_t distance_G = 0;
uint16_t pitch_G = 0;
uint16_t roll_G = 0;
uint16_t yaw_G = 0;
uint8_t isStacking_G = 0;


A a;
Reset r;
FindMount fm;
Climb c;
Peak pk;
Descent ds;
Pro1 pro1;
Pro2 pro2;
Pro3 pro3;
Pro4 pro4;
Pro5 pro5;
Pro6 pro6;
Pro7 pro7;
Pro8 pro8;


void setup()
{
  motors.setSpeeds(0, 0);
  MySerial.begin(9600);
  while (!MySerial){
    delay(1);
  }

  pinMode(trig, OUTPUT);
  pinMode(echo, INPUT);
  digitalWrite(trig, LOW);
  pinMode(13, OUTPUT);

  initColorSensor();

  button.waitForButton();
  auto_calib();
  tone(3, 220);
  delay(200);
  noTone(3);

  button.waitForButton();
  setupCompass();
  tone(3, 220);
  delay(200);
  noTone(3);
}

void loop()
{
  getColor();
  color_G = (uint8_t)Nearest_Neighbor();
  updateAttitude();
  readUltrasonicCached();

  if (button.getSingleDebouncedPress()) {
    Mode nowMode = MM.getModeNow();
    if (nowMode == Mode::Mode0_A) {
      MM.changeMode(Mode::Forward);
    } else if (nowMode == Mode::Reset) {
      MM.changeMode(Mode::Mode0_A);
    } else {
      MM.changeModeForce(Mode::Reset);
    }
  }

  checkBlackLine();
  mode_G = MM.play();
  receive();
  debugStatus();

  Mode cur = MM.getModeNow();
  if (cur == Mode::BlackLine || cur == Mode::Return || cur == Mode::Resume) {
    delay(10);
  } else {
    delay(30);
  }
}
