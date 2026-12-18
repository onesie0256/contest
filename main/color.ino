#include "Adafruit_TCS34725.h"
#include "head.hpp"
Adafruit_TCS34725 tcs = Adafruit_TCS34725(TCS34725_INTEGRATIONTIME_2_4MS, TCS34725_GAIN_60X);
#define cal_time 3000

unsigned int r_min = 30000, g_min = 30000, b_min = 30000;
unsigned int r_max = 0, g_max = 0, b_max = 0;


#define max_colors 8  //NN: 識別したい色の数
unsigned int ave_colors[max_colors][3] = {
  { 255, 255, 255 },  //白識別：red, green, blue 値
  { 34, 41, 49 },     //黒識別：red, green, blue 値
  { 123, 3, 8 },      //赤
  { 27, 70, 22 },    //緑
  { 3, 39, 122 },     //青
  { 35, 139, 221 },   //シアン
  { 119, 5, 49 },     //マゼンタ
  { 255, 255, 93 }    //イエロー
};

void setupColor()
{
  Wire.begin();
  tcs.begin();
}

void getColor()
{
  float red,green,blue;
  tcs.getRGB(&red, &green, &blue);
  //r_G = map(int(red), r_min, r_max, 0, 255);
  //g_G = map(int(green), g_min, g_max, 0, 255);
  //b_G = map(int(blue), b_min, b_max, 0, 255);

  unsigned int r_hi = (r_max > r_min) ? r_max : (r_min + 1);
  unsigned int g_hi = (g_max > g_min) ? g_max : (g_min + 1);
  unsigned int b_hi = (b_max > b_min) ? b_max : (b_min + 1);
  r_G = (uint8_t)constrain(map((long)red, (long)r_min, (long)r_hi, 0L, 255L), 0L, 255L);
  g_G = (uint8_t)constrain(map((long)green, (long)g_min, (long)g_hi, 0L, 255L), 0L, 255L);
  b_G = (uint8_t)constrain(map((long)blue, (long)b_min, (long)b_hi, 0L, 255L), 0L, 255L);
}

void auto_calib() {

  unsigned long timeInit;
  timeInit = millis();

  float red,green,blue;
  motors.setSpeeds(60, 60); 

  while (1) {
    tcs.getRGB(&red, &green, &blue);
    if (red > r_max) r_max = red;
    if (red < r_min) r_min = red;
    Serial.print("r_min, r_max = ");
    Serial.print(r_min);
    Serial.print(", ");
    Serial.println(r_max);

    if (green > g_max) g_max = green;
    if (green < g_min) g_min = green;
    Serial.print("g_min, g_max = ");
    Serial.print(g_min);
    Serial.print(", ");
    Serial.println(g_max);

    if (blue > b_max) b_max = blue;
    if (blue < b_min) b_min = blue;
    Serial.print("b_min, b_max = ");
    Serial.print(b_min);
    Serial.print(", ");
    Serial.println(b_max);
    delay(10);
    if (millis() - timeInit > cal_time) {
      motors.setSpeeds(0, 0);
      if (r_max <= r_min) r_max = r_min + 1;
      if (g_max <= g_min) g_max = g_min + 1;
      if (b_max <= b_min) b_max = b_min + 1;
      return;
    }
  }
}

Color Nearest_Neighbor() {
  int color = -1;
  float minDistance = 9999999;
  float distance;

  for (int i = 0; i < max_colors; i++) {  // i は設定したカラーのラベル
    distance = sqrt((float)((r_G - ave_colors[i][0]) * (r_G - ave_colors[i][0])) + (float)((g_G - ave_colors[i][1]) * (g_G - ave_colors[i][1])) + (float)((b_G - ave_colors[i][2]) * (b_G - ave_colors[i][2])));

   // 黒色は基準RGBから一定距離以内の場合だけ認める
if (i == 1 && distance > 45.0) {
  continue;
}

if (distance < minDistance) {
  minDistance = distance;
  color = i;
}
  }

  Color rtn;

  switch (color) {
    case 0: rtn = Color::White; break;
    case 1: rtn = Color::Black; break;
    case 2: rtn = Color::Red; break;
    case 3: rtn = Color::Green; break;
    case 4: rtn = Color::Blue; break;
    case 5: rtn = Color::Cyan; break;
    case 6: rtn = Color::Magenta; break;
    case 7: rtn = Color::Yellow; break;
    default: rtn = Color::UNKNOWN;
  }

  return rtn;
}

void manualColor()
{
  r_min = 36; g_min = 48; b_min = 60;
  r_max = 255; g_max = 255; b_max = 255;
}