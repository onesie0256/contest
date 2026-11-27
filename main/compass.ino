#include <Wire.h>
#include <LSM303.h>
#include <math.h>
#include "head.hpp"

#define CALIBRATION_SAMPLES 50  // 地磁気キャリブレーション時のサンプル取得回数
#define CRB_REG_M_2_5GAUSS 0x60 // ±2.5ガウス設定
#define CRA_REG_M_220HZ 0x1C    // 220Hz アップデートレート

LSM303 compass;

const int BLACK_TH = 50;
Side startSide = Side::Unknown;

static const float COMPASS_NS_TOLERANCE_DEG = 20.0f;
static const int COMPASS_SAMPLES = 3;
static const int COMPASS_SAMPLE_MS = 200;
static const int COMPASS_NEED_SAME = 2;

int norm(float v, float vmin, float vmax)
{
  float span = vmax - vmin;
  if (span < 1) span = 1;
  float n = (v - vmin) * 255.0f / span;
  if (n < 0) n = 0;
  if (n > 255) n = 255;
  return (int)n;
}

// 任意の角度を0以上360未満にそろえる。
float normalizeHeading(float heading)
{
  if (!isfinite(heading)) {
    return NAN;
  }
  float normalized = fmodf(heading, 360.0f);
  return normalized < 0.0f ? normalized + 360.0f : normalized;
}

float readHeading()
{
  compass.read();
  if (compass.timeoutOccurred()) {
    return NAN;
  }

  float x_span = (float)compass.m_max.x - compass.m_min.x;
  float y_span = (float)compass.m_max.y - compass.m_min.y;
  if (x_span <= 0.0f || y_span <= 0.0f) {
    return NAN;
  }

  float x_scaled = 2.0f * ((float)compass.m.x - compass.m_min.x) / x_span - 1.0f;
  float y_scaled = 2.0f * ((float)compass.m.y - compass.m_min.y) / y_span - 1.0f;

  float angle = atan2f(y_scaled, x_scaled) * 180.0f / (float)PI;
  return normalizeHeading(angle);
}

void updateAttitude()
{
  float h = readHeading();
  if (isfinite(h)) {
    yaw_G = (int16_t)lroundf(h) % 360;
    if (yaw_G < 0) yaw_G += 360;
  }

  if (compass.timeoutOccurred()) {
    return;
  }

  static bool seeded = false;
  static float ax = 0.0f, ay = 0.0f, az = 0.0f;
  float rx = (float)compass.a.x;
  float ry = (float)compass.a.y;
  float rz = (float)compass.a.z;
  if (rx * rx + ry * ry + rz * rz <= 100.0f) {
    return;
  }
  if (!seeded) {
    ax = rx; ay = ry; az = rz;
    seeded = true;
  } else {
    ax = 0.4f * rx + 0.6f * ax;
    ay = 0.4f * ry + 0.6f * ay;
    az = 0.4f * rz + 0.6f * az;
  }

  float p = atan2f(ax, az) * 180.0f / (float)PI;
  float r = atan2f(ay, az) * 180.0f / (float)PI;
  pitch_G = (int16_t)lroundf(p);
  roll_G = (int16_t)lroundf(r);
  angle_G = (uint16_t)lroundf(sqrtf(p * p + r * r));
}

float getHomeHeading()
{
  if (startSide == Side::North) return 0.0f;
  if (startSide == Side::South) return 180.0f;
  return NAN;
}

Color getOwnGoalColor()
{
  if (startSide == Side::North) return Color::Blue;
  if (startSide == Side::South) return Color::Red;
  return Color::UNKNOWN;
}

void calibrationCompass()
{
  unsigned int index;

  LSM303::vector<int16_t> running_min = {32767, 32767, 32767};
  LSM303::vector<int16_t> running_max = {-32767, -32767, -32767};

  // モータを左右逆回転させてその場で回転し、全方位の磁気データを収集
  motors.setLeftSpeed(200);
  motors.setRightSpeed(-200);

  for (index = 0; index < CALIBRATION_SAMPLES; index++)
  {
    compass.read();
    running_min.x = min(running_min.x, compass.m.x);
    running_min.y = min(running_min.y, compass.m.y);
    running_min.z = min(running_min.z, compass.m.z);

    running_max.x = max(running_max.x, compass.m.x);
    running_max.y = max(running_max.y, compass.m.y);
    running_max.z = max(running_max.z, compass.m.z);
    delay(50);
  }

  motors.setLeftSpeed(0);
  motors.setRightSpeed(0);

  // 最大値・最小値をセット
  compass.m_max.x = running_max.x;
  compass.m_max.y = running_max.y;
  compass.m_max.z = running_max.z;
  compass.m_min.x = running_min.x;
  compass.m_min.y = running_min.y;
  compass.m_min.z = running_min.z;
}

// スタート位置での向きから自陣側を記憶する（最終的に逆向きを返すことで自分のゴールがどちら側か正しく判定するようにしている）。
Side classifyStartSide(float heading)
{
  if (!isfinite(heading)) {
    return Side::Unknown;
  }
  heading = normalizeHeading(heading);
  if (heading <= COMPASS_NS_TOLERANCE_DEG || heading >= 360.0f - COMPASS_NS_TOLERANCE_DEG) {
    return Side::North;
  }
  if (fabsf(heading - 180.0f) <= COMPASS_NS_TOLERANCE_DEG) {
    return Side::South;
  }
  return Side::Unknown;
}

Side judgeStartSide()
{
  int north = 0;
  int south = 0;
  for (int i = 0; i < COMPASS_SAMPLES; i++) {
    Side side = classifyStartSide(readHeading());
    if (side == Side::North) north++;
    if (side == Side::South) south++;
    if (i < COMPASS_SAMPLES - 1) {
      delay(COMPASS_SAMPLE_MS);
    }
  }
  if (north >= COMPASS_NEED_SAME) return Side::South;
  if (south >= COMPASS_NEED_SAME) return Side::North;
  return Side::Unknown;
}

void calibrationStartSide()
{
  motors.setSpeeds(0, 0);
  startSide = Side::Unknown;
  while (startSide == Side::Unknown) {
    MySerial.println(F("スタート位置にロボットを置き、ボタンを押してください"));
    button.waitForButton();
    startSide = judgeStartSide();
    if (startSide == Side::Unknown) {
      MySerial.println(F("判定に失敗しました。向きを直して、もう一度ボタンを押してください"));
    }
  }
  if (startSide == Side::North) {
    MySerial.println(F("成功: スタート位置での向きを記憶 (北)"));
  } else {
    MySerial.println(F("成功: スタート位置での向きを記憶 (南)"));
  }
}

void setupCompass()
{
  Wire.begin();
  compass.init();
  compass.enableDefault();
  compass.setTimeout(30);
  compass.writeReg(LSM303::CRB_REG_M, CRB_REG_M_2_5GAUSS);
  compass.writeReg(LSM303::CRA_REG_M, CRA_REG_M_220HZ);
  delay(1000);
  calibrationCompass();
  calibrationStartSide();
}

void checkBlackLine()
{
  // mode_GはMM.play()後に更新されるため、遷移直後も正しい現在値で判定する。
  switch (MM.getModeNow()) {
    case Mode::Forward:
    case Mode::Avoid:
    case Mode::FindMount:
    case Mode::Return: // 保持中の黒枠もPro5へ。元のModeへ戻る。
      break;
    default:
      return;
  }

  // Color::UNKNOWN の間は暫定行動（境界遷移しない）
  if (color_G == (uint8_t)Color::Black) {
    MM.changeMode(Mode::BlackLine);
  }
}