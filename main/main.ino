#include <Wire.h>
#include <LSM303.h> //何故かここを消すとコンパイルエラー
#include <ZumoMotors.h>
#include <Pushbutton.h>
#include "head.hpp"
#include "Ultrasonic.hpp" 
#include "TestClass.hpp"
#include "MountClass.hpp"
#include "PacketType.h"
#include "ResetClass.hpp"


/* _Gが付いてるこれらの変数の内容がprocessingに送られる! */
Mode mode_G = Mode::Mode0_A;
uint8_t r_G = 0;
uint8_t g_G = 0;
uint8_t b_G = 0;
uint8_t color_G = 0;
uint8_t distance_G = 0;
int16_t pitch_G = 0;
int16_t roll_G = 0;
int16_t yaw_G = 0;
uint8_t isStacking_G = 0;
uint16_t angle_G = 0;



A a;
Reset r;
FindMount fm;
Climb c;
Peak peak;
Descent descent;
Mode0_B m0b;
Pro1 pro1;
Pro2 pro2;
Pro3 pro3;
Pro4 pro4;
Pro5 pro5;
Pro6 pro6;
Pro7 pro7;


void setup()
{
  MySerial.begin(9600);
  while (!MySerial){
    delay(1);
  }

  // 超音波センサの初期化
  pinMode(trig, OUTPUT);
  pinMode(echo, INPUT);
  digitalWrite(trig, LOW);
  a = A();
  r = Reset();
  fm = FindMount();
  c = Climb();
  peak = Peak();
  descent = Descent();
  m0b = Mode0_B();

  setupColor();

  button.waitForButton(); 
  //auto_calib();
  manualColor();
  tone(3,220);
  delay(200);
  noTone(3);

  button.waitForButton(); 
  setupCompass();
  tone(3,440);
  delay(200);
  noTone(3);
  delay(200);
  tone(3,440);
  delay(1000);
  noTone(3);

  pinMode(13,OUTPUT);
  button.waitForButton();
}

void loop()
{
  getColor();
  averageHeadingLP();
  color_G = (uint8_t)Nearest_Neighbor(); 
  if (isButtonPressed()) {
    if (MM.getModeNow() == Mode::Mode0_A) {
      MM.changeMode(Mode::Forward);
    } 
    else if (MM.getModeNow() == Mode::Mode0_B) {
      MM.changeMode(Mode::FindMount);
    }
    else {
      MM.changeMode(Mode::Reset);
    }
  }

  checkBlackLine();
  mode_G = MM.play();
  receive();
  debugStatus();
  // 地磁気回転中の更新遅れを抑える。超音波を使う通常モードは従来どおり。
  if (MM.getModeNow() == Mode::BlackLine || MM.getModeNow() == Mode::Peak) delay(10);
  else delay(50);
}
