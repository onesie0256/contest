#include "head.hpp"
#pragma once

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
    isFirst = true; //
    f += 55;
    //MySerial.println("A");
  }

  void execute(long startTime , long nowTime){
    if (isFirst){
      //tone(3,this->f);
      //MySerial.println("tone");
      isFirst = false;
    }

    // MySerial.print("A:");
    // MySerial.print(startTime);
    // MySerial.print(" ");
    // MySerial.println(nowTime);

    // if (nowTime - startTime >= 5000){
    //   //noTone(3);
    //   MM.changeMode(Mode::Forward);
    // }
  }
};
 
/*******************************************
 * Pro1 / Forward : 直進
 * 2秒間直進したらRotateへ移行
 * 15cm以内に障害物を検知したらJudgeへ移行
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

  
  void execute(long startTime, long nowTime) override {

    // 超音波センサで距離を測定
    int dist = readUltrasonicDistance();

    // Processingに距離を送る
    if (dist < 0) {
      distance_G = 255;
    } else {
      distance_G = constrain(dist, 0, 255);
    }

    // 30cm以内に障害物を検知したらJudgeへ
    if (dist >= 0 && dist <= FORWARD_DETECT_DISTANCE) {
      motors.setSpeeds(0, 0);
      MM.changeMode(Mode::Judge);
      return;
    }

    // 2秒経過したらRotateへ
    if (nowTime - startTime >= FORWARD_TIME) {
      motors.setSpeeds(0, 0);
      MM.changeMode(Mode::Rotate);
      return;
    }

    // 直進
    motors.setSpeeds(FORWARD_SPEED, FORWARD_SPEED);
  }

};


/*******************************************
 * Pro2 / Judge : ロボットとコップの判定
 *
 * 1秒間停止
 * 最初の5回の距離の平均を基準にする
 * 基準から5cm以上変化した状態が3回続く
 *   → ロボットと判定してRotateへ
 * 3秒間移動が確認されない
 *   → コップと判定してObtainへ
 ******************************************/

static const int JUDGE_WAIT_MS = 1000;
static const int JUDGE_MEASURE_MS = 3000;

static const int JUDGE_SAMPLE_INTERVAL = 100;
static const int JUDGE_BASELINE_SAMPLES = 5;
static const int JUDGE_MOVE_THRESHOLD = 5;
static const int JUDGE_MOVE_CONFIRM_COUNT = 3;

class Pro2 : public ModeClass
{
private:
  bool measuring = false;

  long measureStartTime = 0;
  long lastSampleTime = 0;

  int baselineSum = 0;
  int baselineCount = 0;
  int baselineDist = -1;

  int movedCount = 0;

public:

  Pro2(){
    this->myMode = Mode::Judge;
    MM.set(this);
  }

  void whenChanged() override{

    measuring = false;

    baselineSum = 0;
    baselineCount = 0;
    baselineDist = -1;

    movedCount = 0;

    motors.setSpeeds(0, 0);

    MySerial.println("Judge Start");
  }

  void execute(long startTime, long nowTime) override{

    // Judge中は常に停止
    motors.setSpeeds(0, 0);

    // 最初の1秒間は停止
    if (!measuring){

      if (nowTime - startTime >= JUDGE_WAIT_MS){

        measuring = true;
        measureStartTime = nowTime;
        lastSampleTime = nowTime;

        MySerial.println("Distance measurement start");
      }

      return;
    }

    // 100msごとに測定
    if (nowTime - lastSampleTime < JUDGE_SAMPLE_INTERVAL){
      return;
    }

    lastSampleTime = nowTime;

    int dist = readUltrasonicDistance();

    // 測定に失敗した場合は無視
    if (dist < 0){
      return;
    }

    distance_G = constrain(dist, 0, 255);

    // 最初の5回で基準距離を計算
    if (baselineCount < JUDGE_BASELINE_SAMPLES){

      baselineSum += dist;
      baselineCount++;

      if (baselineCount == JUDGE_BASELINE_SAMPLES){

        baselineDist = baselineSum / JUDGE_BASELINE_SAMPLES;

        MySerial.print("Baseline Distance: ");
        MySerial.println(baselineDist);
      }

      return;
    }

    // 基準距離から5cm以上変化したか確認
    if (abs(dist - baselineDist) >= JUDGE_MOVE_THRESHOLD){

      movedCount++;

      MySerial.print("Movement candidate: ");
      MySerial.println(movedCount);

    } else {

      // 元の距離に戻ったらカウントをリセット
      movedCount = 0;
    }

    // 3回連続で変化した場合だけロボットと判定
    if (movedCount >= JUDGE_MOVE_CONFIRM_COUNT){

      MySerial.println("Robot detected");

      motors.setSpeeds(0, 0);
      MM.changeMode(Mode::Rotate);

      return;
    }

    // 3秒間移動が確認されなければコップ
    if (nowTime - measureStartTime >= JUDGE_MEASURE_MS){

      MySerial.println("Cup detected");

      motors.setSpeeds(0, 0);
      MM.changeMode(Mode::Obtain);

      return;
    }
  }
};


/*******************************************
 * Pro3 / Obtain : コップを取りに行く
 *
 * 直進しながら距離を測定
 * 急激な距離変化を検知したら停止
 * 3秒間様子を見て元に戻ればObtain再開
 * 戻らなければRotateへ移行
 ******************************************/

static const int OBTAIN_SPEED = 150;
static const int OBTAIN_DISTANCE = 5;

// 距離の急激な変化を判断する閾値
static const int OBTAIN_CHANGE_THRESHOLD = 10;

// 停止して様子を見る時間
static const int OBTAIN_WAIT_MS = 3000;

// 元の距離に戻ったと判断する許容範囲
static const int OBTAIN_RECOVERY_RANGE = 5;

class Pro3 : public ModeClass
{
private:

  int previousDist = -1;

  // 異常な距離変化を確認中か
  bool waiting = false;

  // 急変する前の正常な距離
  int normalDist = -1;

  // 停止した時刻
  long waitStartTime = 0;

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

    MySerial.println("pro3 Obtain Start");
  }

  void execute(long startTime, long nowTime) override{

    int dist = readUltrasonicDistance();

    // 測定失敗時
    if (dist < 0){
      motors.setSpeeds(0, 0);
      return;
    }

    // 距離の異常変化を確認中
    if (waiting){

      motors.setSpeeds(0, 0);

      // 3秒経過するまで待つ
      if (nowTime - waitStartTime < OBTAIN_WAIT_MS){
        return;
      }

      // 元の正常な距離に戻ったか確認
      if (abs(dist - normalDist) <= OBTAIN_RECOVERY_RANGE){

        MySerial.println("Distance recovered");

        // Obtainを再開
        waiting = false;
        previousDist = dist;

        return;
      }

      // 元の距離に戻らなかった
      MySerial.println("Distance not recovered");

      motors.setSpeeds(0, 0);

      MM.changeMode(Mode::Rotate);
      return;
    }

    // 最初の正常な距離を記録
    if (previousDist < 0){

      previousDist = dist;
      normalDist = dist;
    }

    // 4cm以内に到達
    if (dist <= OBTAIN_DISTANCE){

      motors.setSpeeds(0, 0);

      MySerial.println("4cm reached");

      MM.changeMode(Mode::Return);
      return;
    }

    // 急激な距離変化を検知
    if (abs(dist - previousDist) >= OBTAIN_CHANGE_THRESHOLD){

      motors.setSpeeds(0, 0);

      // 変化する前の正常な距離を保存
      normalDist = previousDist;

      waiting = true;
      waitStartTime = nowTime;

      MySerial.println("Sudden distance change");

      return;
    }

    // 正常な距離を更新
    previousDist = dist;
    normalDist = dist;

    // 直進
    motors.setSpeeds(OBTAIN_SPEED, OBTAIN_SPEED);
  }
};


/*******************************************
 * Pro4 / Return : ゴールへ帰還
 ******************************************/

static const int RETURN_TURN_HOME_SPEED = 150;
static const int RETURN_TURN_HOME_MS    = 1000;

static const int RETURN_DRIVE_SPEED     = 120;
static const int RETURN_TURN_SPEED      = 150;
static const int RETURN_LEFT_TURN_MS    = 1100;

class Pro4 : public ModeClass
{
private:
  // BlackLineからReturnに戻った直後の方向修正を1回だけ行う
  bool handledBlackLineReturn = false;

  // Obtainから移行したときに自陣方向を向く
  void turnToHome(){

    motors.setSpeeds(RETURN_TURN_HOME_SPEED, -RETURN_TURN_HOME_SPEED);
    delay(RETURN_TURN_HOME_MS);

    motors.setSpeeds(0, 0);
    delay(500);
  }

  // 黒線を回避する
  void avoidBlackFrame(){

    // 左回転
    motors.setSpeeds(-RETURN_TURN_SPEED, RETURN_TURN_SPEED);
    delay(RETURN_LEFT_TURN_MS);

    // 少し前進
    motors.setSpeeds(RETURN_DRIVE_SPEED, RETURN_DRIVE_SPEED);
    delay(70);

    motors.setSpeeds(0, 0);
    delay(100);

    // ★ 回避後にカラーセンサを読み直す
    getColor();
    color_G = (uint8_t)Nearest_Neighbor();

    // まだ黒線上なら反対方向へ大きく回転
    if (color_G == (uint8_t)Color::Black){

      motors.setSpeeds(RETURN_TURN_SPEED, -RETURN_TURN_SPEED);
      delay(RETURN_LEFT_TURN_MS * 1.9);

      motors.setSpeeds(0, 0);
      delay(200);
    }
  }

public:

  Pro4(){
    this->myMode = Mode::Return;
    MM.set(this);
  }

 void whenChanged() override{

  motors.setSpeeds(0, 0);
  handledBlackLineReturn = false;

  MySerial.println("Return Start");

  // ObtainからReturnに入ったときだけ初期方向へ回転
  if (MM.getModePrev() != Mode::BlackLine){
    turnToHome();
  }
}

  void execute(long startTime, long nowTime) override{

    Color c = (Color)color_G;

    // 赤または青を踏んだらゴール
    if (c == Color::Red || c == Color::Blue){

      motors.setSpeeds(0, 0);

      MySerial.println("Goal detected");

      MM.changeMode(Mode::Resume);
      return;
    }

    // // 黒線を踏んだら回避
    // if (c == Color::Black){

    //   motors.setSpeeds(0, 0);

    //   avoidBlackFrame();
    //   return;
    // }

    // // BlackLineからReturnに戻った直後だけ、自陣方向への修正を行う
    // if (MM.getModePrev() == Mode::BlackLine && !handledBlackLineReturn){
    //   handledBlackLineReturn = true;
    //   motors.setSpeeds(0, 0);
    //   turnToHome();
    //   return;
    // }

    // それ以外は直進
    motors.setSpeeds(RETURN_DRIVE_SPEED, RETURN_DRIVE_SPEED);
  }
};

/*******************************************
 * Pro5 / BlackLine : 黒枠から後退 → sensorTurn() → 前進 → 元のModeへ復帰
 * 現在の進入方位と Mode::Return / startSide により目標方位を選択する。
 * コーナーの識別とライントレースは未実装（Issue）。
 ******************************************/
static const int BLACKLINE_SPEED = 200;
static const unsigned long BLACKLINE_BACK_MS = 100;
static const unsigned long BLACKLINE_FORWARD_MS = 200;
static const int SENSOR_TURN_PWM = 180;                // 減速せずに回転するPWM（要実測）
static const float SENSOR_TURN_STOP_LEAD_DEG = 8.0f;   // 惰性と更新遅れを見込む停止先読み角（要実測）
static const unsigned long SENSOR_TURN_TIMEOUT_MS = 6000;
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
    resumeMode = MM.getModePrev();
    motors.setSpeeds(0, 0);
    // 走行中に回転しない前提で、侵入方位を黒検出時に1回だけ計測する。
    float approach = readHeading();
    targetHeading = chooseBlackLineTarget(approach, resumeMode, startSide);
    phase = Phase::Backward;
    phaseStart = millis();
  }

  void execute(long startTime, long nowTime) override{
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
        {
          float heading = readHeading();
          if (!isfinite(heading)) return; // 次周期に再計測する
          turnDirection = shortestAngleError(targetHeading, heading) >= 0.0f ? 1 : -1;
        }
        return;

      case Phase::Turning:
        if (sensorTurn(targetHeading, turnDirection)){
          phase = Phase::Forward;
          phaseStart = now;
          return;
        }
        if (now - phaseStart >= SENSOR_TURN_TIMEOUT_MS){
          motors.setSpeeds(0, 0);
          MM.changeMode(Mode::Error); // 無限回転を避ける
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

  // Return中に黒線を踏んだ場合
  if (resumeMode == Mode::Return){

    motors.setSpeeds(0, 0);

    MySerial.println("Return BlackLine Recovery");

    // ① 180度回転
    turnBy180();

    // ② 少し前進
    motors.setSpeeds(RETURN_DRIVE_SPEED, RETURN_DRIVE_SPEED);
    delay(300);

    motors.setSpeeds(0, 0);
    delay(200);

    // ③ 最初に記憶した自陣方向へ向きを修正
    rotateToOwnGoal();

    // ④ Returnへ復帰
    MM.changeMode(Mode::Return);
    return;
  }

  // Return以外は従来の黒線回避
  unsigned long time =
      (unsigned long)nowTime - (unsigned long)startTime;

  if (time < BLACKLINE_BACK_MS){

    motors.setSpeeds(-BLACKLINE_SPEED, -BLACKLINE_SPEED);

  }else if (time < BLACKLINE_BACK_MS + turnTime){

    motors.setSpeeds(BLACKLINE_SPEED, -BLACKLINE_SPEED);

  }else if (time < BLACKLINE_BACK_MS + turnTime + BLACKLINE_FORWARD_MS){

    motors.setSpeeds(BLACKLINE_SPEED, BLACKLINE_SPEED);

  }else{

    motors.setSpeeds(0, 0);
    MM.changeMode(resumeMode);
  }
}

 
};

/*******************************************
 * Pro6 / Rotate : 回転・障害物検知
 *
 * 1秒間回転
 * 15cm以内に障害物を検知したらJudgeへ
 * 障害物がなければForwardへ
 ******************************************/

static const int ROTATE_SPEED = 150;
static const int ROTATE_TIME = 1000;
static const int ROTATE_DETECT_DISTANCE = 30;

class Pro6 : public ModeClass
{
  private:
  // Judgeから移行した場合、Rotate中の障害物判定を無効にする
  bool ignoreObstacle = false;
public:

  Pro6(){
    this->myMode = Mode::Rotate;
    MM.set(this);
  }

 void whenChanged() override{

    motors.setSpeeds(0, 0);

    // 直前のモードがJudgeなら障害物判定を無効にする
    ignoreObstacle = (MM.getModePrev() == Mode::Judge);

    MySerial.println("Rotate Start");
}
 
  void execute(long startTime, long nowTime) override {

    // 超音波センサで距離を測定
    int dist = readUltrasonicDistance();

    // Processingに距離を送る
    if (dist < 0) {
      distance_G = 255;
    } else {
      distance_G = constrain(dist, 0, 255);
    }

    // Judgeから移行した場合は障害物判定をしない
    if (!ignoreObstacle) {

      // 30cm以内に障害物を検知したらJudgeへ
      if (dist >= 0 && dist <= ROTATE_DETECT_DISTANCE) {
        motors.setSpeeds(0, 0);
        MM.changeMode(Mode::Judge);
        return;
      }
    }

    // 1秒経過したらForwardへ
    if (nowTime - startTime >= ROTATE_TIME) {
      motors.setSpeeds(0, 0);
      MM.changeMode(Mode::Forward);
      return;
    }

    // その場で右回転
    motors.setSpeeds(ROTATE_SPEED, -ROTATE_SPEED);
}

};

/*******************************************
 * Resume : ゴール後にフィールドへ復帰
 ******************************************/

static const int RESUME_BACK_SPEED = 150;
static const int RESUME_BACK_TIME  = 300;

static const int RESUME_TURN_SPEED = 200;
static const int RESUME_TURN_TIME  = 1000;

class Pro7 : public ModeClass
{
public:

  Pro7(){
    this->myMode = Mode::Resume;
    MM.set(this);
  }

  void whenChanged() override{

    motors.setSpeeds(0, 0);

    MySerial.println("Resume Start");
  }

  void execute(long startTime, long nowTime) override{

    // 少し後退
    motors.setSpeeds(-RESUME_BACK_SPEED, -RESUME_BACK_SPEED);
    delay(RESUME_BACK_TIME);

    motors.setSpeeds(0, 0);
    delay(200);

    // 180度回転
    motors.setSpeeds(RESUME_TURN_SPEED, -RESUME_TURN_SPEED);
    delay(RESUME_TURN_TIME);

    motors.setSpeeds(0, 0);
    delay(300);

    // Forwardへ復帰
    MM.changeMode(Mode::Forward);
  }
};

/* ================================================================
 * pro11 / CompassCalib : スタート位置での向きから、自ゴールがどちら側かを判定
 * スタート位置に置いてボタンを押す
 *   → 0.1sごとに3回、向きを取る
 *   → 同じ側(北 or 南)が2回以上 : 記憶して成功を出力し、Forwardへ進む
 *   → それ以外(東西など)       : このモードのまま成功するまでループ
 *補足 最適化されてない、ほんとはここにあるべきコードじゃないはず
 * ================================================================ */

static const float COMPASS_NS_TOLERANCE_DEG = 20.0;  //南北とみなす許容角(±)
static const int   COMPASS_SAMPLES          = 3;     //向きを取る回数
static const int   COMPASS_SAMPLE_MS        = 100;   //その間隔
static const int   COMPASS_NEED_SAME        = 2;     //同じ側がこの回数以上なら採用

class Pro11 : public ModeClass
{
private:
  /* 1回分の向き(0〜360°)を 北/南/それ以外 に分類する */
  Side classify(float heading){
    if (heading <= COMPASS_NS_TOLERANCE_DEG || heading >= 360.0 - COMPASS_NS_TOLERANCE_DEG){
      return Side::North;
    }
    if (heading >= 180.0 - COMPASS_NS_TOLERANCE_DEG && heading <= 180.0 + COMPASS_NS_TOLERANCE_DEG){
      return Side::South;
    }
    return Side::Unknown;
  }

  /* 0.1sごとに3回向きを取って判定する. 判定できなければUnknown */
  Side judge(){
    int north = 0;
    int south = 0;

    for (int i = 0; i < COMPASS_SAMPLES; i++){
      float heading = readHeading();
      Side side = classify(heading);
      MySerial.println("pro11");

      if (side == Side::North) north++;
      if (side == Side::South) south++;

      if (i < COMPASS_SAMPLES - 1){
        delay(COMPASS_SAMPLE_MS);
      }
    }

    if (north >= COMPASS_NEED_SAME) return Side::North;
    if (south >= COMPASS_NEED_SAME) return Side::South;
    return Side::Unknown;
  }

public:
  Pro11(){
    this->myMode = Mode::CompassCalib;
    MM.set(this);
  }

  void whenChanged() override{
    MySerial.println(F("スタート位置にロボットを置き、ボタンを押してください"));
  }

  void execute(long startTime , long nowTime) override{
    if (!button.getSingleDebouncedPress()){
      return;
    }

    Side side = judge();

    if (side == Side::Unknown){
      MySerial.println(F("東西向き(または判定不能)でした。向きを直して、もう一度ボタンを押してください"));
      return;
    }

    //startSide = side;
    if (side == Side::North){
      MySerial.println(F("成功: スタート位置での向きを記憶しました (北)"));
    }else{
      MySerial.println(F("成功: スタート位置での向きを記憶しました (南)"));
    }

    MM.changeMode(Mode::Forward);
  }
};

/*******************************************
 * Pro6 / Rotate : 回転・障害物検知
 *
 * 1秒間回転
 * 15cm以内に障害物を検知したらJudgeへ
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

    // 超音波センサで距離を測定
    int dist = readUltrasonicDistance();

    // 15cm以内に障害物を検知
    if (dist >= 0 && dist <= ROTATE_DETECT_DISTANCE){

      motors.setSpeeds(0, 0);

      MySerial.println("Object detected in Rotate");

      MM.changeMode(Mode::Judge);
      return;
    }

    // 1秒経過したらForwardへ
    if (nowTime - startTime >= ROTATE_TIME){

      motors.setSpeeds(0, 0);

      MM.changeMode(Mode::Forward);
      return;
    }

    // その場で右回転
    motors.setSpeeds(ROTATE_SPEED, -ROTATE_SPEED);
  }
};

