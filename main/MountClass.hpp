#pragma once
#include "head.hpp"
#include "TestClass.hpp" // shortestAngleError()
#include <math.h>

/*******************************************************************
 * 機体B : 山登り種目
 *
 *  FindMount : 向きを保って直進し,傾きを検知したら Climb へ
 *  Climb     : 加速度センサで最も急な登り方向へ向かって登る.
 *              途中で指定時間だけ高さを保って山を周回し,再び登る.頂上(平ら)に着いたら Peak へ
 *  Peak      : 少し前進してコップを捉え,停止 → コップごと自陣(北 or 南)へ旋回 → Descent へ
 *  Descent   : 自陣方向を保って下る.平地に戻ったら MOUNT_NEXT_MODE へ
 *
 * 方位は readHeading() / rotateToOwnGoal() と同じ「北0°・時計回り+」の系で扱う.
 * (yaw_G は -90° ずれた系なので mountHeading() で変換して使う)
 *******************************************************************/

/* ---------- 調整用パラメータ(要実測) ---------- */

// 操舵の向き. 向きを保つはずが逆に曲がっていく場合は -1 にする
static const int   MOUNT_STEER_SIGN = -1;

// 直進中の向き保持 PI 制御
static const float MOUNT_KP        = 10.0f;
static const float MOUNT_KI        = 2.0f / 1000.0f; // [1/ms]
static const float MOUNT_PI_RANGE  = 45.0f;          // |e|がこれ以下の時だけ積分する
static const float MOUNT_I_MAX     = 60.0f;          // 積分項の上限
static const float MOUNT_U_MAX     = 180.0f;         // 操舵量の上限

// 傾き判定 (angle_G[deg]). 連続 MOUNT_CONFIRM_COUNT 回満たしたら確定
static const int   MOUNT_CONFIRM_COUNT_FIND = 3;
static const int   MOUNT_CONFIRM_COUNT_PEAK = 1;
static const int   CLIMB_START_DEG     = 8;  // これ以上傾いたら登り始め
static const int   PEAK_FLAT_DEG       = 3;   // 登坂中これ以下になったら頂上
static const int   DESCENT_TILT_DEG    = 8;  // 頂上からこれ以上傾いたら下り始め
static const int   GROUND_FLAT_DEG     = 1;   // 下り中これ以下になったら平地

// FindMount
static const int   FIND_SPEED = 350;

// Climb
static const int           CLIMB_SPEED      = 200;
static const int           CLIMB_SPEED_POWERED = 250;
static const unsigned long CLIMB_MIN_MS     = 1000;    // 登り始め直後の誤判定防止
static const unsigned long CLIMB_TIMEOUT_MS = 40000;   // 頂上が判定できなくても Peak へ進む

// Climb : 加速度センサで「最も急な登り方向」へ向かう
// 軸と符号の決め方(Processing で pitch_G / roll_G を見ながら):
//  1. 平地に置いた時の pitch_G / roll_G を *_OFFSET に入れる(取り付けの傾き補正)
//  2. 斜面をまっすぐ登る向きに置く → 大きく変わった方が前後軸.
//     pitch_G なら CLIMB_FWD_IS_PITCH = true. その値が正になるよう CLIMB_FWD_SIGN を選ぶ
//  3. そこから左に45°回して置く(登り方向が右側) → もう一方の値が正になるよう CLIMB_SIDE_SIGN を選ぶ
static const bool  CLIMB_FWD_IS_PITCH     = true;
static const int   CLIMB_FWD_SIGN         = 1;
static const int   CLIMB_SIDE_SIGN        = 1;
static const float CLIMB_PITCH_OFFSET     = 0.0f;  // 平地での pitch_G [deg]
static const float CLIMB_ROLL_OFFSET      = 0.0f;  // 平地での roll_G [deg]
static const float CLIMB_SLOPE_KP         = 4.0f;  // ふらつく場合は下げる
static const int   CLIMB_GRADIENT_MIN_DEG = 4;     // これ未満の傾きでは登り方向が不正確なので今の向きを保つ

// Climb 途中の周回 : 登り方向を機体の真横に置いて等高線に沿って走り,高さを保ったまま山を回る
//   登る(ORBIT_START_MS) → 周回(ORBIT_DURATION_MS) → 再び登って頂上へ
static const unsigned long ORBIT_START_MS        = 2000;   // 登り始めてから周回に入るまでの時間(高さを決める)
static unsigned long       ORBIT_DURATION_MS     = 8000;  // 周回する時間. 0 で周回しない
static const unsigned long ORBIT_DURATION_MS_BLUE = 6000;
static const unsigned long ORBIT_DURATION_MS_RED = 7500;
static int                 ORBIT_DIRECTION       = 1;      // 1: 上から見て時計回り(山が右側) / -1: 反時計回り
static const int           ORBIT_SPEED           = 180;
static const float         ORBIT_UPHILL_BIAS_DEG = 10.0f;   // 下にずり落ちる場合は増やす / 登っていく場合は減らす(負も可)
static const float         ORBIT_KP              = 4.0f;
static const float         ORBIT_KI              = 5.0f / 1000.0f; // [1/ms] 曲がり続けるのに必要な操舵量を積分で補う
static const float         ORBIT_I_MAX           = 100.0f;

// Peak
static const int           PEAK_APPROACH_SPEED  = 60;
static const unsigned long PEAK_APPROACH_MS     = 300;  // 頂上で少し前進してコップを捉える
static const unsigned long PEAK_SETTLE_MS       = 300;  // 停止して揺れ・ローパスの遅れを落ち着かせる
static const int           PEAK_TURN_PWM        = 120;  // コップを落とさないようゆっくり旋回
static const float         PEAK_TURN_LEAD_DEG   = 5.0f; // 惰性を見込んで早めに止める角度
static const unsigned long PEAK_TURN_TIMEOUT_MS = 5000;

// Descent
static const int           DESCENT_SPEED      = 80;
static const unsigned long DESCENT_TIMEOUT_MS = 15000;
static const Mode          MOUNT_NEXT_MODE    = Mode::Return; // 下山後にコップを自陣ゴールへ運ぶ

// モード遷移時のブザー
static const unsigned long MOUNT_BEEP_MS = 150;

/* ---------- 共通処理 ---------- */

// yaw_G(ローパス済み) を readHeading() と同じ北0°の系に直す
inline float mountHeading()
{
  return normalizeHeading((float)yaw_G + 90.0f);
}

// 自陣の方位. rotateToOwnGoal() と同じ定義 (北:0°, 南:180°)
inline float ownSideHeading()
{
  if (startSide == Side::North) return 0.0f;
  if (startSide == Side::South) return 180.0f;
  return NAN;
}

// 傾きの条件が連続で成立したかを数える
class TiltCounter
{
private:
  int count = 0;
  int countMax = 0;
public:
  void reset(int confirmCount){ count = 0; countMax = confirmCount;}
  bool update(bool cond){
    count = cond ? count + 1 : 0;
    return count >= countMax;
  }
};

// 目標方位を保って前進する(PI制御)
class HeadingKeeper
{
private:
  float sumI = 0.0f;
  unsigned long timePrev = 0;

public:
  void reset(){
    sumI = 0.0f;
    timePrev = millis();
  }

  void drive(int baseSpeed, float target){
    unsigned long now = millis();
    float dt = (float)(now - timePrev);
    timePrev = now;

    float e = shortestAngleError(target, mountHeading()); // -180 <= e < 180
    if (fabsf(e) <= MOUNT_PI_RANGE){
      sumI += MOUNT_KI * e * dt;
      sumI = constrain(sumI, -MOUNT_I_MAX, MOUNT_I_MAX);
    }

    float u = MOUNT_KP * e + sumI;
    u = constrain(u, -MOUNT_U_MAX, MOUNT_U_MAX) * MOUNT_STEER_SIGN;

    // e > 0 (時計回りに回りたい) → 左を速く
    motors.setSpeeds(baseSpeed + (int)u, baseSpeed - (int)u);
  }
};

inline void mountBeepStart(unsigned int freq){ tone(3, freq); }
inline void mountBeepUpdate(long startTime, long nowTime){
  if (nowTime - startTime > (long)MOUNT_BEEP_MS) noTone(3);
}


/*******************************************
 * FindMount : 山へ向かって直進
 ******************************************/
class FindMount : public ModeClass
{
private:
  HeadingKeeper keeper;
  TiltCounter tilted;
  float target = NAN;

public:
  FindMount(){
    this->myMode = Mode::FindMount;
    MM.set(this);
  }

  void whenChanged() override{
    target = mountHeading(); // 置かれた向きのまま真っすぐ進む
    keeper.reset();
    tilted.reset(MOUNT_CONFIRM_COUNT_FIND);
    motors.setSpeeds(FIND_SPEED, FIND_SPEED);
  }

  void execute(long startTime , long nowTime) override{
    //keeper.drive(FIND_SPEED, target);

    if (tilted.update(angle_G >= CLIMB_START_DEG)){
      MM.changeMode(Mode::Climb);
    }
  }
};


/*******************************************
 * Climb : 山を登る
 ******************************************/
class Climb : public ModeClass
{
private:
  enum class Phase { Up, Orbit, UpAgain };
  Phase phase = Phase::Up;
  unsigned long phaseStart = 0;

  HeadingKeeper keeper;
  TiltCounter flat;
  float target = NAN;        // 傾きが小さい時に保つ方位
  bool followingSlope = false;

  // 斜面に沿った操舵の積分項(周回で使う)
  float slopeSumI = 0.0f;
  unsigned long slopeTimePrev = 0;

  // 登り方向が機体正面から何度ずれているか [deg] (+:右 / -:左, 真後ろで±180)
  // 加速度の水平成分は登り方向を指すので,左右の傾きが0になる向き = 最も急な登り方向
  static float uphillError(){
    float pitch = (float)pitch_G - CLIMB_PITCH_OFFSET;
    float roll  = (float)roll_G  - CLIMB_ROLL_OFFSET;
    float fwd   = CLIMB_FWD_SIGN  * (CLIMB_FWD_IS_PITCH ? pitch : roll);
    float side  = CLIMB_SIDE_SIGN * (CLIMB_FWD_IS_PITCH ? roll  : pitch);
    return atan2f(side, fwd) * 180.0f / PI;
  }

  void resetSteer(){
    slopeSumI = 0.0f;
    slopeTimePrev = millis();
    keeper.reset();
  }

  void nextPhase(Phase p, unsigned int beepFreq){
    phase = p;
    phaseStart = millis();
    resetSteer();
    mountBeepStart(beepFreq);
  }

  // 登り方向を機体正面から uphillTarget[deg] の位置に保ちながら進む
  //   0      : まっすぐ登る
  //   ±90    : 登り方向を真横に置く = 等高線に沿って周回(高さを保つ)
  void driveOnSlope(int baseSpeed, float uphillTarget, float kp, float ki, float iMax){
    unsigned long now = millis();
    float dt = (float)(now - slopeTimePrev);
    slopeTimePrev = now;

    if (angle_G < CLIMB_GRADIENT_MIN_DEG){
      // 傾きが小さい(頂上付近など)と登り方向が不正確 → 直前の向きを保つ
      if (followingSlope){
        target = mountHeading();
        keeper.reset();
        followingSlope = false;
      }
      keeper.drive(baseSpeed, target);
      return;
    }
    followingSlope = true;

    // err > 0 : 登り方向が狙いより右にある → 右(時計回り)に曲がる
    float err = shortestAngleError(uphillError(), uphillTarget);
    if (ki > 0.0f && fabsf(err) <= MOUNT_PI_RANGE){
      slopeSumI += ki * err * dt;
      slopeSumI = constrain(slopeSumI, -iMax, iMax);
    }

    float u = kp * err + slopeSumI;
    u = constrain(u, -MOUNT_U_MAX, MOUNT_U_MAX) * MOUNT_STEER_SIGN;
    motors.setSpeeds(baseSpeed + (int)u, baseSpeed - (int)u);
  }

public:
  Climb(){
    this->myMode = Mode::Climb;
    MM.set(this);
  }

  void whenChanged() override{
    target = mountHeading();
    followingSlope = false;
    flat.reset(MOUNT_CONFIRM_COUNT_PEAK);
    nextPhase(Phase::Up, 330);

    if (startSide == Side::North){
      ORBIT_DIRECTION = -1;//1;
      ORBIT_DURATION_MS = ORBIT_DURATION_MS_BLUE;
    }
    else if (startSide == Side::South){
      ORBIT_DIRECTION = -1;
      ORBIT_DURATION_MS = ORBIT_DURATION_MS_RED;
    }
    // 斜面で止まると登れなくなるので停止しない
  }

  void execute(long startTime , long nowTime) override{
    unsigned long now = (unsigned long)nowTime;
    unsigned long inPhase = now - phaseStart;
    mountBeepUpdate((long)phaseStart, nowTime);

    // 登っている時間の合計(周回時間は含めない)
    unsigned long climbTime = 0;

    switch (phase){
      case Phase::Up:

        // if (color_G == (uint8_t)Color::Black){
        //   motors.setSpeeds(CLIMB_SPEED_POWERED, CLIMB_SPEED_POWERED);
        // }
        // else {
             driveOnSlope(CLIMB_SPEED, 0.0f, CLIMB_SLOPE_KP, 0.0f, 0.0f);
        // }
        climbTime = inPhase;
        if (ORBIT_DURATION_MS > 0 && inPhase >= ORBIT_START_MS){
          flat.reset(MOUNT_CONFIRM_COUNT_PEAK);
          nextPhase(Phase::Orbit, 660);
          return;
        }
        break;

      case Phase::Orbit: {
        // 登り方向を真横(少しだけ前寄り)に置いて等高線に沿って進む
        float uphillTarget = ORBIT_DIRECTION * (90.0f - ORBIT_UPHILL_BIAS_DEG);
        driveOnSlope(ORBIT_SPEED, uphillTarget, ORBIT_KP, ORBIT_KI, ORBIT_I_MAX);
        if (inPhase >= ORBIT_DURATION_MS){
          nextPhase(Phase::UpAgain, 330);
        }
        return; // 周回中は頂上判定をしない
      }

      case Phase::UpAgain:
        driveOnSlope(CLIMB_SPEED_POWERED, 0.0f, CLIMB_SLOPE_KP, 0.0f, 0.0f);
        climbTime = ORBIT_START_MS + inPhase;
        break;
    }

    bool isFlat = (climbTime >= CLIMB_MIN_MS) && (angle_G <= PEAK_FLAT_DEG);
    if (flat.update(isFlat) || climbTime >= CLIMB_TIMEOUT_MS){
      MM.changeMode(Mode::Peak);
    }
  }
};


/*******************************************
 * Peak : 頂上でコップと共に自陣の方を向く
 ******************************************/
class Peak : public ModeClass
{
private:
  enum class Phase { Approach, Settle, Turn, AfterTurn };
  Phase phase = Phase::Approach;
  unsigned long phaseStart = 0;
  float target = NAN;
  int turnDirection = 1;

  void nextPhase(Phase p){
    phase = p;
    phaseStart = millis();
  }

public:
  Peak(){
    this->myMode = Mode::Peak;
    MM.set(this);
  }

  void whenChanged() override{
    target = ownSideHeading();
    nextPhase(Phase::Approach);
    mountBeepStart(440);
  }

  void execute(long startTime , long nowTime) override{
    mountBeepUpdate(startTime, nowTime);
    unsigned long now = (unsigned long)nowTime;

    if (isnan(target)){
      motors.setSpeeds(0, 0);
      MM.changeMode(Mode::Error); // 自陣が未確定
      return;
    }

    switch (phase){
      case Phase::Approach:
        // 少し前進してコップを機体の前に収める
        if (now - phaseStart < PEAK_APPROACH_MS){
          motors.setSpeeds(PEAK_APPROACH_SPEED, PEAK_APPROACH_SPEED);
          return;
        }
        motors.setSpeeds(0, 0);
        nextPhase(Phase::Settle);
        return;

      case Phase::Settle: {
        motors.setSpeeds(0, 0);
        if (now - phaseStart < PEAK_SETTLE_MS) return;

        // 頂上は平らなので,ここでの生の方位は正確
        float heading = readHeading();
        if (!isfinite(heading)) return; // 次周期に再計測
        // 回転方向は最初に1回だけ決める(行き過ぎで往復しないように)
        turnDirection = shortestAngleError(target, heading) >= 0.0f ? 1 : -1;
        nextPhase(Phase::Turn);
        return;
      }

      case Phase::Turn: {
        float heading = readHeading(); // ローパスの遅れを避けるため生の値を使う
        if (!isfinite(heading)){
          motors.setSpeeds(0, 0);
          return;
        }

        float remaining = turnDirection * shortestAngleError(target, heading);
        if (remaining <= PEAK_TURN_LEAD_DEG || now - phaseStart >= PEAK_TURN_TIMEOUT_MS){
          motors.setSpeeds(0, 0);
          nextPhase(Phase::AfterTurn);
          return;
        }

        int pwm = PEAK_TURN_PWM * turnDirection * MOUNT_STEER_SIGN;
        motors.setSpeeds(pwm, -pwm);
        return;
      }

      case Phase::AfterTurn:
        motors.setSpeeds(0, 0);
        if (now - phaseStart >= PEAK_SETTLE_MS){
          MM.changeMode(Mode::Forward);
        }
        return;
    }
  }
};


/*******************************************
 * Descent : 自陣方向へ山を下る
 ******************************************/
class Descent : public ModeClass
{
private:
  enum class Phase { OnTop, Sloping };
  Phase phase = Phase::OnTop;
  HeadingKeeper keeper;
  TiltCounter counter;
  float target = NAN;

public:
  Descent(){
    this->myMode = Mode::Descent;
    MM.set(this);
  }

  void whenChanged() override{
    target = ownSideHeading();
    phase = Phase::OnTop;
    keeper.reset();
    counter.reset(MOUNT_CONFIRM_COUNT_FIND);
    mountBeepStart(550);
  }

  void execute(long startTime , long nowTime) override{
    mountBeepUpdate(startTime, nowTime);

    if (isnan(target)){
      motors.setSpeeds(0, 0);
      MM.changeMode(Mode::Error);
      return;
    }

    keeper.drive(DESCENT_SPEED, target);

    bool finished = false;
    if (phase == Phase::OnTop){
      // 頂上の平らな所 → 斜面に入ったら下り中へ
      if (counter.update(angle_G >= DESCENT_TILT_DEG)){
        phase = Phase::Sloping;
        counter.reset(MOUNT_CONFIRM_COUNT_FIND);
      }
    } else {
      // 斜面 → 平地に戻ったら下山完了
      finished = counter.update(angle_G <= GROUND_FLAT_DEG);
    }

    if (finished || nowTime - startTime >= (long)DESCENT_TIMEOUT_MS){
      motors.setSpeeds(0, 0);
      MM.changeMode(MOUNT_NEXT_MODE);
    }
  }
};