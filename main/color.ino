#include "Adafruit_TCS34725.h"
#include "head.hpp"
Adafruit_TCS34725 tcs = Adafruit_TCS34725(TCS34725_INTEGRATIONTIME_2_4MS, TCS34725_GAIN_60X);
#define cal_time 3000

unsigned int r_min = 30000, g_min = 30000, b_min = 30000;
unsigned int r_max = 0, g_max = 0, b_max = 0;
static bool tcsReady = false;

#define max_colors 8  //NN: 識別したい色の数
unsigned int ave_colors[max_colors][3] = {
  { 255, 255, 255 },  //白識別：red, green, blue 値
  { 34, 41, 49 },     //黒識別：red, green, blue 値
  { 123, 3, 8 },      //赤
  { 48, 110, 54 },    //緑
  { 3, 39, 122 },     //青
  { 35, 139, 221 },   //シアン
  { 119, 5, 49 },     //マゼンタ
  { 255, 255, 93 }    //イエロー
};

static uint8_t clampMap255(int val, unsigned int vmin, unsigned int vmax)
{
  if (vmax <= vmin) {
    return (uint8_t)constrain(val, 0, 255);
  }
  long mapped = ((long)val - (long)vmin) * 255L / (long)(vmax - vmin);
  return (uint8_t)constrain(mapped, 0L, 255L);
}

void initColorSensor()
{
  tcsReady = tcs.begin();
}

void getColor()
{
  if (!tcsReady) {
    return;
  }
  float red, green, blue;
  tcs.getRGB(&red, &green, &blue);
  r_G = clampMap255((int)red, r_min, r_max);
  g_G = clampMap255((int)green, g_min, g_max);
  b_G = clampMap255((int)blue, b_min, b_max);
}

void auto_calib()
{
  if (!tcsReady) {
    initColorSensor();
  }
  if (!tcsReady) {
    return;
  }

  r_min = 30000; g_min = 30000; b_min = 30000;
  r_max = 0; g_max = 0; b_max = 0;

  unsigned long timeInit = millis();
  float red, green, blue;
  motors.setSpeeds(60, 60);

  while (millis() - timeInit <= cal_time) {
    tcs.getRGB(&red, &green, &blue);
    unsigned int ri = (unsigned int)constrain((int)red, 0, 255);
    unsigned int gi = (unsigned int)constrain((int)green, 0, 255);
    unsigned int bi = (unsigned int)constrain((int)blue, 0, 255);

    if (ri > r_max) r_max = ri;
    if (ri < r_min) r_min = ri;
    if (gi > g_max) g_max = gi;
    if (gi < g_min) g_min = gi;
    if (bi > b_max) b_max = bi;
    if (bi < b_min) b_min = bi;

    delay(10);
  }
  motors.setSpeeds(0, 0);
}

Color Nearest_Neighbor()
{
  if (!tcsReady) {
    return Color::UNKNOWN;
  }

  int color = -1;
  float minDistance = 9999999.0f;

  for (int i = 0; i < max_colors; i++) {  // i は設定したカラーのラベル
    float dr = (float)r_G - (float)ave_colors[i][0];
    float dg = (float)g_G - (float)ave_colors[i][1];
    float db = (float)b_G - (float)ave_colors[i][2];
    float distance = sqrtf(dr * dr + dg * dg + db * db);

    if (distance < minDistance) {  //最短距離の判定
      minDistance = distance;
      color = i;
    }
  }

  switch (color) {
    case 0: return Color::White;
    case 1: return Color::Black;
    case 2: return Color::Red;
    case 3: return Color::Green;
    case 4: return Color::Blue;
    case 5: return Color::Cyan;
    case 6: return Color::Magenta;
    case 7: return Color::Yellow;
    default: return Color::UNKNOWN;
  }
}
