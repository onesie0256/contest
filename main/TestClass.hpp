#pragma once
#include "head.hpp"

class A : public ModeClass
{
private:
  bool isFirst = true;
  int f = 220;

public:
  A(){
    this->myMode = Mode::Mode0_A;
    MM.set(this);
  }

  void whenChanged() override{
    isFirst = true;
    f += 55;
  }

  void execute(long startTime , long nowTime) override{
    (void)startTime;
    (void)nowTime;
    if (isFirst){
      isFirst = false;
    }

    // MySerial.print("A:");
    // MySerial.print(startTime);
    // MySerial.print(" ");
    // MySerial.println(nowTime);

    if (nowTime - startTime >= 5000){
      //noTone(3);
      MM.changeMode(Mode::Forward);
    }
    // 初期状態では停止し、loop()でユーザボタンによる開始を待つ。
    motors.setSpeeds(0, 0);
  }
};

/*******************************************
 * Pro1 / Forward : 直進
 * 2秒間直進したらRotateへ移行
 * 30cm以内に障害物を検知したらJudgeへ移行
 ******************************************/

static const int FORWARD_SPEED = 200;
static const int FORWARD_TIME = 2000;
static const int FORWARD_DETECT_DISTANCE = 30;

class Pro1 : public ModeClass
{
public:
  Pro1(){
    this->myMode = Mode::Forward;
    MM.set(this);
  }

  void whenChanged() override{
    motors.setSpeeds(0, 0);
    MySerial.println("Forward Start");
  }

  void execute(long startTime, long nowTime) override{
    int dist = readUltrasonicCached();

    if (dist >= 0 && dist <= FORWARD_DETECT_DISTANCE){
      motors.setSpeeds(0, 0);
      MySerial.println("Object detected in Forward");
      MM.changeMode(Mode::Judge);
      return;
    }

    if (nowTime - startTime >= FORWARD_TIME){
      motors.setSpeeds(0, 0);
      MM.changeMode(Mode::Rotate);
      return;
    }

    motors.setSpeeds(FORWARD_SPEED, FORWARD_SPEED);
  }
};

/*******************************************
 * Pro2 / Judge : ロボットとコップの判定
 *
 * 安定待機後、距離変化を監視
 * 移動検知 → Avoid
 * 静止物（コップ） → Obtain
 * 対象喪失・タイムアウト → Rotate
 ******************************************/

static const int JUDGE_WAIT_MS = 500;
static const int JUDGE_MEASURE_MS = 1500;
static const int JUDGE_MAX_MS = 3000;
static const int JUDGE_LOST_MS = 600;
static const int JUDGE_MOVE_THRESHOLD = 4;
static const int JUDGE_BASELINE_SAMPLES = 3;
static const int JUDGE_MOVE_CONFIRM = 2;

class Pro2 : public ModeClass
{
private:
  bool measuring = false;
  int baselineSum = 0;
  int baselineSamples = 0;
  int baselineDist = -1;
  int movedCount = 0;
  long measureStartTime = 0;
  long lastValidTime = 0;

public:
  Pro2(){
    this->myMode = Mode::Judge;
    MM.set(this);
  }

  void whenChanged() override{
    measuring = false;
    baselineSum = 0;
    baselineSamples = 0;
    baselineDist = -1;
    movedCount = 0;
    measureStartTime = 0;
    lastValidTime = millis();

    motors.setSpeeds(0, 0);
    MySerial.println("pro2 Judge Start");
  }

  void execute(long startTime, long nowTime) override{
    motors.setSpeeds(0, 0);

    if (nowTime - startTime >= JUDGE_MAX_MS){
      MM.changeMode(Mode::Rotate);
      return;
    }

    bool isFresh = false;
    int dist = readUltrasonicCached(&isFresh);

    if (!measuring){
      if (nowTime - startTime >= JUDGE_WAIT_MS){
        measuring = true;
        measureStartTime = nowTime;
        lastValidTime = nowTime;
        MySerial.println("Distance measurement start");
      }
      return;
    }

    if (!isFresh){
      return;
    }

    if (dist < 0 || dist > FORWARD_DETECT_DISTANCE + 10){
      if (nowTime - lastValidTime >= JUDGE_LOST_MS){
        MySerial.println("Target lost in Judge");
        MM.changeMode(Mode::Rotate);
      }
      return;
    }

    lastValidTime = nowTime;

    if (baselineSamples < JUDGE_BASELINE_SAMPLES){
      baselineSum += dist;
      baselineSamples++;
      baselineDist = baselineSum / baselineSamples;
      return;
    }

    if (abs(dist - baselineDist) >= JUDGE_MOVE_THRESHOLD){
      movedCount++;
      if (movedCount >= JUDGE_MOVE_CONFIRM){
        MySerial.println("Robot detected");
        MM.changeMode(Mode::Avoid);
        return;
      }
    } else {
      movedCount = 0;
    }

    if (nowTime - measureStartTime >= JUDGE_MEASURE_MS){
      MySerial.println("Cup detected");
      MM.changeMode(Mode::Obtain);
      return;
    }
  }
};


/*******************************************
 * Pro3 / Obtain : コップを取りに行く
 *
 * 直進しながら距離を測定
 * 急激な距離変化を検知したら停止して様子見
 * 距離が戻る／安定すれば再開、戻らない・ロスト・タイムアウトならRotate
 * 進んでも距離が縮まらない（静止ロボット/壁）場合はAvoidへ
 ******************************************/

static const int OBTAIN_SPEED = 150;
static const int OBTAIN_DISTANCE = 5;
static const int OBTAIN_CHANGE_THRESHOLD = 10;
static const int OBTAIN_WAIT_MS = 1500;
static const int OBTAIN_RECOVERY_RANGE = 5;
static const int OBTAIN_LOST_MS = 600;
static const int OBTAIN_TIMEOUT_MS = 5000;
static const int OBTAIN_STALL_MS = 2500;

class Pro3 : public ModeClass
{
private:
  int previousDist = -1;
  bool waiting = false;
  int normalDist = -1;
  long waitStartTime = 0;
  long lastValidTime = 0;
  int nearCount = 0;
  int stallStartDist = -1;
  long stallStartTime = 0;

public:
  Pro3(){
    this->myMode = Mode::Obtain;
    MM.set(this);
  }

  void whenChanged() override{
    motors.setSpeeds(0, 0);
    previousDist = -1;
    normalDist = -1;
    waiting = false;
    waitStartTime = 0;
    lastValidTime = millis();
    nearCount = 0;
    stallStartDist = -1;
    stallStartTime = millis();

    MySerial.println("pro3 Obtain Start");
  }

  void execute(long startTime, long nowTime) override{
    if (nowTime - startTime >= OBTAIN_TIMEOUT_MS){
      motors.setSpeeds(0, 0);
      MM.changeMode(Mode::Rotate);
      return;
    }

    bool isFresh = false;
    int dist = readUltrasonicCached(&isFresh);

    if (waiting){
      motors.setSpeeds(0, 0);
      if (nowTime - waitStartTime < OBTAIN_WAIT_MS){
        return;
      }
      if (dist >= 0 && abs(dist - normalDist) <= OBTAIN_RECOVERY_RANGE){
        MySerial.println("Distance recovered");
        waiting = false;
        previousDist = dist;
        lastValidTime = nowTime;
        stallStartDist = dist;
        stallStartTime = nowTime;
        return;
      }
      MySerial.println("Distance not recovered");
      MM.changeMode(Mode::Rotate);
      return;
    }

    if (dist < 0){
      motors.setSpeeds(0, 0);
      if (nowTime - lastValidTime >= OBTAIN_LOST_MS){
        MM.changeMode(Mode::Rotate);
      }
      return;
    }

    if (isFresh){
      lastValidTime = nowTime;

      if (previousDist < 0){
        previousDist = dist;
        normalDist = dist;
        stallStartDist = dist;
        stallStartTime = nowTime;
      }

      if (abs(dist - previousDist) >= OBTAIN_CHANGE_THRESHOLD){
        motors.setSpeeds(0, 0);
        normalDist = previousDist;
        waiting = true;
        waitStartTime = nowTime;
        nearCount = 0;
        MySerial.println("Sudden distance change");
        return;
      }

      if (dist <= OBTAIN_DISTANCE){
        nearCount++;
        if (nearCount >= 2){
          motors.setSpeeds(0, 0);
          MySerial.println("Cup captured");
          MM.changeMode(Mode::Return);
          return;
        }
        motors.setSpeeds(0, 0);
        previousDist = dist;
        return;
      }
      nearCount = 0;

      if (stallStartDist >= 0 && dist <= stallStartDist - 2){
        stallStartDist = dist;
        stallStartTime = nowTime;
      } else if (nowTime - stallStartTime >= OBTAIN_STALL_MS){
        motors.setSpeeds(0, 0);
        MySerial.println("Obtain stalled");
        MM.changeMode(Mode::Avoid);
        return;
      }

      previousDist = dist;
      normalDist = dist;
    }

    motors.setSpeeds(OBTAIN_SPEED, OBTAIN_SPEED);
  }
};

// 前方宣言（sensorTurn / shortestAngleError を Pro4 / Pro7 からも利用する）
float shortestAngleError(float target, float current);
bool sensorTurn(float target, int direction);

static const int RETURN_TURN_HOME_SPEED = 180;
static const int RETURN_TURN_HOME_MS    = 1000;
static const int RETURN_DRIVE_SPEED     = 130;
static const unsigned long RETURN_TURN_TIMEOUT_MS = 2600;
static const float RETURN_SKIP_TURN_DEG = 20.0f;
static const float RETURN_GOAL_ALIGN_DEG = 45.0f;

/*******************************************
 * Pro4 / Return : コップを持って帰陣する
 * コンパスで自陣方向(北0°/南180°)へ向いて直進し、
 * 自陣ゴールラインを正しい向きで踏んだら Resume へ移行する。
 * 相手ゴールラインを踏んだ場合は BlackLine で引き返す。
 ******************************************/
class Pro4 : public ModeClass
{
private:
  enum class Phase { TurnToHome, DriveHome };
  Phase phase = Phase::TurnToHome;
  float targetHeading = NAN;
  int turnDirection = 1;
  unsigned long phaseStart = 0;

  void startTurnPhase(unsigned long now){
    phase = Phase::TurnToHome;
    phaseStart = now;
    if (isfinite(targetHeading)){
      float h = readHeading();
      if (isfinite(h)){
        float err = shortestAngleError(targetHeading, h);
        if (fabsf(err) <= RETURN_SKIP_TURN_DEG){
          phase = Phase::DriveHome;
          return;
        }
        turnDirection = err >= 0.0f ? 1 : -1;
        return;
      }
    }
    turnDirection = 1;
  }

public:
  Pro4(){
    this->myMode = Mode::Return;
    MM.set(this);
  }

  void whenChanged() override{
    MySerial.println("pro4");
    targetHeading = getHomeHeading();
    motors.setSpeeds(0, 0);

    // BlackLineから戻る場合、帰陣開始時の180度旋回を再実行しない。
    if (MM.getModePrev() == Mode::BlackLine){
      phase = Phase::DriveHome;
      phaseStart = millis();
      return;
    }
    startTurnPhase(millis());
  }

  void execute(long startTime , long nowTime) override{
    (void)startTime;
    unsigned long now = (unsigned long)nowTime;

    if (phase == Phase::TurnToHome){
      if (isfinite(targetHeading)){
        if (sensorTurn(targetHeading, turnDirection) || (now - phaseStart >= RETURN_TURN_TIMEOUT_MS)){
          motors.setSpeeds(0, 0);
          phase = Phase::DriveHome;
          phaseStart = now;
        }
        return;
      }
      // コンパス未確定時の時間旋回フォールバック
      if (now - phaseStart < (unsigned long)RETURN_TURN_HOME_MS){
        motors.setSpeeds(RETURN_TURN_HOME_SPEED, -RETURN_TURN_HOME_SPEED);
        return;
      }
      motors.setSpeeds(0, 0);
      phase = Phase::DriveHome;
      phaseStart = now;
      return;
    }

    // DriveHome フェーズ
    Color c = (Color)color_G;
    Color ownColor = getOwnGoalColor();

    if (c != Color::UNKNOWN){
      if (ownColor != Color::UNKNOWN){
        Color oppColor = (ownColor == Color::Blue) ? Color::Red : Color::Blue;
        if (c == oppColor){
          motors.setSpeeds(0, 0);
          MM.changeMode(Mode::BlackLine);
          return;
        }
        if (c == ownColor){
          float h = isfinite(targetHeading) ? readHeading() : NAN;
          if (!isfinite(targetHeading) || !isfinite(h) || fabsf(shortestAngleError(targetHeading, h)) <= RETURN_GOAL_ALIGN_DEG){
            motors.setSpeeds(0, 0);
            MM.changeMode(Mode::Resume);
            return;
          }
          // ゴールラインに対して横向きに接触した場合はその場で向き直す
          motors.setSpeeds(0, 0);
          startTurnPhase(now);
          return;
        }
      } else if (c == Color::Red || c == Color::Blue){
        motors.setSpeeds(0, 0);
        MM.changeMode(Mode::Resume);
        return;
      }
    }

    if (isfinite(targetHeading)){
      float h = readHeading();
      if (isfinite(h)){
        float err = shortestAngleError(targetHeading, h);
        if (fabsf(err) > RETURN_GOAL_ALIGN_DEG){
          startTurnPhase(now);
          return;
        }
        int corr = constrain((int)(1.5f * err), -40, 40);
        motors.setSpeeds(RETURN_DRIVE_SPEED + corr, RETURN_DRIVE_SPEED - corr);
        return;
      }
    }

    motors.setSpeeds(RETURN_DRIVE_SPEED, RETURN_DRIVE_SPEED);
  }
};

/*******************************************
 * Pro5 / BlackLine : 黒枠から後退 → sensorTurn() → 前進 → 元のModeへ復帰
 * 現在の進入方位と Mode::Return / startSide により目標方位を選択する。
 * 実験運用のため Mode::Error への停止遷移はコメントアウトし、フォールバック復帰する。
 ******************************************/
static const int BLACKLINE_SPEED = 200;
static const unsigned long BLACKLINE_BACK_MS = 100;
static const unsigned long BLACKLINE_FORWARD_MS = 200;
static const unsigned long BLACKLINE_FALLBACK_TURN_MS = 750;
static const int SENSOR_TURN_PWM = 180;                // 減速せずに回転するPWM（要実測）
static const float SENSOR_TURN_STOP_LEAD_DEG = 8.0f;   // 惰性と更新遅れを見込む停止先読み角（要実測）
static const unsigned long SENSOR_TURN_TIMEOUT_MS = 2400;
static const float BLACKLINE_SEARCH_TILT_DEG = 45.0f; // 探索: 相手方向と内側方向を均等に
static const float BLACKLINE_RETURN_TILT_DEG = 25.0f; // 帰陣: 自陣方向を優先
static const int BLACKLINE_SEARCH_JITTER_DEG = 15;    // 探索時のみ±15度の乱数

// 現方位から目標方位への最短の符号付き角度差 [-180, 180)
float shortestAngleError(float target, float current)
{
  return normalizeHeading(target - current + 180.0f) - 180.0f;
}

// 直進時の方位・戻り先モード・自陣から、黒枠回避の目標角を一度だけ決める。
float chooseBlackLineTarget(float approach, Mode resumeMode, Side homeSide)
{
  if (!isfinite(approach) || homeSide == Side::Unknown)
    return NAN;

  // 北0°、東90°、南180°、西270°
  bool hitEast =
      sin(normalizeHeading(approach) * PI / 180.0f) >= 0.0f;

  bool carrying = (resumeMode == Mode::Return);

  bool aimSouth = carrying
      ? (homeSide == Side::South)
      : (homeSide == Side::North);

  float tilt = carrying
      ? BLACKLINE_RETURN_TILT_DEG
      : BLACKLINE_SEARCH_TILT_DEG;

  float target;

  if (aimSouth) {
    target = hitEast ? 180.0f + tilt : 180.0f - tilt;
  } else {
    target = hitEast ? 360.0f - tilt : tilt;
  }

  if (!carrying) {
    target += random(
      -BLACKLINE_SEARCH_JITTER_DEG,
      BLACKLINE_SEARCH_JITTER_DEG + 1
    );
  }

  return normalizeHeading(target);
}

// 一定PWMで最短方向へ回転し、停止後の行き過ぎを見込んで早めに止める。
// 戻り値 true: 回転完了。false: 回転中（計測不能時は停止）。
// directionは回転開始時に決定し、行き過ぎ時に逆転し続けないよう固定する。
bool sensorTurn(float target, int direction)
{
  float heading = readHeading();
  if (!isfinite(heading)){
    motors.setSpeeds(0, 0);
    return false;
  }

  float remaining = (float)direction * shortestAngleError(target, heading);
  if (remaining <= SENSOR_TURN_STOP_LEAD_DEG){
    motors.setSpeeds(0, 0);
    return true;
  }

  if (direction > 0) motors.setSpeeds(SENSOR_TURN_PWM, -SENSOR_TURN_PWM);
  else               motors.setSpeeds(-SENSOR_TURN_PWM, SENSOR_TURN_PWM);
  return false;
}

class Pro5 : public ModeClass
{
private:
  enum class Phase { Backward, Turning, Forward };
  Phase phase = Phase::Backward;
  Mode resumeMode = Mode::Forward;
  float targetHeading = NAN;
  int turnDirection = 1;
  unsigned long phaseStart = 0;

public:
  Pro5(){
    this->myMode = Mode::BlackLine;
    MM.set(this);
  }

  void whenChanged() override{
    MySerial.println("pro5");
    Mode prev = MM.getModePrev();
    resumeMode = (prev == Mode::BlackLine) ? Mode::Forward : prev;
    motors.setSpeeds(0, 0);
    // 走行中に回転しない前提で、侵入方位を黒検出時に1回だけ計測する。
    float approach = readHeading();
    targetHeading = chooseBlackLineTarget(approach, resumeMode, startSide);
    phase = Phase::Backward;
    phaseStart = millis();
  }

  void execute(long startTime, long nowTime) override{
    (void)startTime;
    unsigned long now = (unsigned long)nowTime;

    switch (phase){
      case Phase::Backward:
        if (now - phaseStart < BLACKLINE_BACK_MS){
          motors.setSpeeds(-BLACKLINE_SPEED, -BLACKLINE_SPEED);
          return;
        }
        motors.setSpeeds(0, 0);
        phase = Phase::Turning;
        phaseStart = now;
        if (isfinite(targetHeading)){
          float heading = readHeading();
          if (isfinite(heading)){
            turnDirection = shortestAngleError(targetHeading, heading) >= 0.0f ? 1 : -1;
          }
        }
        return;

      case Phase::Turning:
        if (!isfinite(targetHeading)){
          // Error遷移は実験用のためコメントアウトし、時間旋回で安全復帰する
          // MM.changeMode(Mode::Error);
          if (now - phaseStart < BLACKLINE_FALLBACK_TURN_MS){
            motors.setSpeeds(SENSOR_TURN_PWM, -SENSOR_TURN_PWM);
            return;
          }
          motors.setSpeeds(0, 0);
          phase = Phase::Forward;
          phaseStart = now;
          return;
        }
        if (sensorTurn(targetHeading, turnDirection)){
          phase = Phase::Forward;
          phaseStart = now;
          return;
        }
        if (now - phaseStart >= SENSOR_TURN_TIMEOUT_MS){
          motors.setSpeeds(0, 0);
          // Error遷移は実験用のためコメントアウトし、前進復帰へ進める
          // MM.changeMode(Mode::Error);
          phase = Phase::Forward;
          phaseStart = now;
        }
        return;

      case Phase::Forward:
        if (now - phaseStart < BLACKLINE_FORWARD_MS){
          motors.setSpeeds(BLACKLINE_SPEED, BLACKLINE_SPEED);
        }else{
          motors.setSpeeds(0, 0);
          MM.changeMode(resumeMode);
        }
        return;
    }
  }
};

/*******************************************
 * Pro6 / Rotate : 回転・障害物検知
 *
 * 1秒間回転
 * 30cm以内に障害物を検知したらJudgeへ
 * 障害物がなければForwardへ
 ******************************************/

static const int ROTATE_SPEED = 150;
static const int ROTATE_TIME = 1000;
static const int ROTATE_DETECT_DISTANCE = 30;

class Pro6 : public ModeClass
{
public:
  Pro6(){
    this->myMode = Mode::Rotate;
    MM.set(this);
  }

  void whenChanged() override{
    motors.setSpeeds(0, 0);
    MySerial.println("Rotate Start");
  }

  void execute(long startTime, long nowTime) override{
    int dist = readUltrasonicCached();

    if (dist >= 0 && dist <= ROTATE_DETECT_DISTANCE){
      motors.setSpeeds(0, 0);
      MySerial.println("Object detected in Rotate");
      MM.changeMode(Mode::Judge);
      return;
    }

    if (nowTime - startTime >= ROTATE_TIME){
      motors.setSpeeds(0, 0);
      MM.changeMode(Mode::Forward);
      return;
    }

    motors.setSpeeds(ROTATE_SPEED, -ROTATE_SPEED);
  }
};

/*******************************************
 * Pro7 / Resume : ゴール押し出し → 自陣線再確認して後退 → フィールド内へ旋回
 ******************************************/

static const int RESUME_PUSH_SPEED = 100;
static const unsigned long RESUME_PUSH_MS = 120;
static const int RESUME_BACK_SPEED = 120;
static const unsigned long RESUME_BACK_MAX_MS = 900;
static const unsigned long RESUME_CLEAR_MS = 120;
static const unsigned long RESUME_TURN_FALLBACK_MS = 950;

class Pro7 : public ModeClass
{
private:
  enum class Phase { PushThrough, BackOut, TurnToField };
  Phase phase = Phase::PushThrough;
  unsigned long phaseStart = 0;
  unsigned long whiteSince = 0;
  bool sawGoalLine = false;
  float fieldHeading = NAN;
  int turnDirection = 1;

  bool isGoalLineColor(Color c, Color ownColor) const {
    if (ownColor != Color::UNKNOWN) return c == ownColor;
    return c == Color::Red || c == Color::Blue;
  }

  void beginTurnPhase(unsigned long now){
    motors.setSpeeds(0, 0);
    phase = Phase::TurnToField;
    phaseStart = now;
    float home = getHomeHeading();
    fieldHeading = isfinite(home) ? normalizeHeading(home + 180.0f) : NAN;
    if (isfinite(fieldHeading)){
      float h = readHeading();
      if (isfinite(h)){
        turnDirection = shortestAngleError(fieldHeading, h) >= 0.0f ? 1 : -1;
        return;
      }
    }
    turnDirection = 1;
  }

public:
  Pro7(){
    this->myMode = Mode::Resume;
    MM.set(this);
  }

  void whenChanged() override{
    MySerial.println("pro7 Resume");
    motors.setSpeeds(0, 0);
    phase = Phase::PushThrough;
    phaseStart = millis();
    whiteSince = 0;
    sawGoalLine = false;
    fieldHeading = NAN;
    turnDirection = 1;
  }

  void execute(long startTime, long nowTime) override{
    (void)startTime;
    unsigned long now = (unsigned long)nowTime;
    Color c = (Color)color_G;
    Color ownColor = getOwnGoalColor();

    if (phase == Phase::PushThrough){
      if (c == Color::Black){
        motors.setSpeeds(0, 0);
        MM.changeMode(Mode::BlackLine);
        return;
      }
      if (c == Color::White){
        // ラインを越えて白に出たため、後退時に自陣線を再取得する
        sawGoalLine = false;
        whiteSince = 0;
        phase = Phase::BackOut;
        phaseStart = now;
        motors.setSpeeds(-RESUME_BACK_SPEED, -RESUME_BACK_SPEED);
        return;
      }
      if (now - phaseStart >= RESUME_PUSH_MS){
        sawGoalLine = isGoalLineColor(c, ownColor);
        whiteSince = 0;
        phase = Phase::BackOut;
        phaseStart = now;
        motors.setSpeeds(-RESUME_BACK_SPEED, -RESUME_BACK_SPEED);
        return;
      }
      motors.setSpeeds(RESUME_PUSH_SPEED, RESUME_PUSH_SPEED);
      return;
    }

    if (phase == Phase::BackOut){
      if (now - phaseStart >= RESUME_BACK_MAX_MS){
        // Errorにせず旋回フェーズへ進めて探索に復帰する
        beginTurnPhase(now);
        return;
      }
      if (c == Color::Black){
        beginTurnPhase(now);
        return;
      }
      if (isGoalLineColor(c, ownColor)){
        sawGoalLine = true;
        whiteSince = 0;
      } else if (c == Color::White && sawGoalLine){
        if (whiteSince == 0) whiteSince = now;
        if (now - whiteSince >= RESUME_CLEAR_MS){
          beginTurnPhase(now);
          return;
        }
      }
      motors.setSpeeds(-RESUME_BACK_SPEED, -RESUME_BACK_SPEED);
      return;
    }

    // TurnToField フェーズ
    if (isfinite(fieldHeading)){
      if (sensorTurn(fieldHeading, turnDirection) || (now - phaseStart >= SENSOR_TURN_TIMEOUT_MS)){
        motors.setSpeeds(0, 0);
        MM.changeMode(Mode::Forward);
      }
      return;
    }
    if (now - phaseStart < RESUME_TURN_FALLBACK_MS){
      motors.setSpeeds(SENSOR_TURN_PWM, -SENSOR_TURN_PWM);
      return;
    }
    motors.setSpeeds(0, 0);
    MM.changeMode(Mode::Forward);
  }
};

/*******************************************
 * Pro8 / Avoid : ロボット・障害物回避
 * 後退 → 旋回（左右交互） → 前進 → Rotateへ復帰
 ******************************************/

static const int AVOID_BACK_SPEED = 140;
static const int AVOID_TURN_SPEED = 160;
static const int AVOID_FORWARD_SPEED = 140;
static const unsigned long AVOID_BACK_MS = 200;
static const unsigned long AVOID_TURN_MS = 450;
static const unsigned long AVOID_FORWARD_MS = 250;

class Pro8 : public ModeClass
{
private:
  enum class Phase { Backward, Turning, Forward };
  Phase phase = Phase::Backward;
  unsigned long phaseStart = 0;
  bool turnRight = true;

public:
  Pro8(){
    this->myMode = Mode::Avoid;
    MM.set(this);
  }

  void whenChanged() override{
    MySerial.println("pro8 Avoid");
    motors.setSpeeds(0, 0);
    phase = Phase::Backward;
    phaseStart = millis();
    turnRight = !turnRight;
  }

  void execute(long startTime, long nowTime) override{
    (void)startTime;
    unsigned long now = (unsigned long)nowTime;

    switch (phase){
      case Phase::Backward:
        if (now - phaseStart < AVOID_BACK_MS){
          motors.setSpeeds(-AVOID_BACK_SPEED, -AVOID_BACK_SPEED);
          return;
        }
        phase = Phase::Turning;
        phaseStart = now;
        return;

      case Phase::Turning:
        if (now - phaseStart < AVOID_TURN_MS){
          if (turnRight) motors.setSpeeds(AVOID_TURN_SPEED, -AVOID_TURN_SPEED);
          else           motors.setSpeeds(-AVOID_TURN_SPEED, AVOID_TURN_SPEED);
          return;
        }
        phase = Phase::Forward;
        phaseStart = now;
        return;

      case Phase::Forward:
        if (now - phaseStart < AVOID_FORWARD_MS){
          motors.setSpeeds(AVOID_FORWARD_SPEED, AVOID_FORWARD_SPEED);
          return;
        }
        motors.setSpeeds(0, 0);
        MM.changeMode(Mode::Rotate);
        return;
    }
  }
};
