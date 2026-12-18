import processing.serial.*;

// head.hpp の enum class Color と同じ順番にすること
final String[] colorToStr = {
  "white", "black", "red", "green", "blue", "cyan", "magenta", "yellow", "UNKNOWN"
};

// head.hpp の enum class Mode と同じ順番にすること
final String[] modeToStr = {
  "Mode0_A", "Forward", "Rotate", "Judge", "Obtain", "Return", "Resume",
  "Mode0_B", "FindMount", "Climb", "Peak", "Descent", "CompassCalib",
   "BlackLine", "Avoid", "Reset", "Error"
};

// 範囲外の値が来ても落ちないように文字列へ変換する
String lookup(String[] table, int index) {
  if (index < 0 || index >= table.length) {
    return "?(" + index + ")";
  }
  return table[index];
}

final int[] origin_x  = {0 , 600 , 0};
final int[] origin_y = {0 , 300 , 300};
// drawWindow 1個分の大きさ (画面 1200x600 を 2x2 に分割)
final int _w = 600;
final int _h = 300;

// 機体ごとの設定。同じ列の機体アドレスとポートが1対1で対応する
final int[] addresses = {37, 38, 39};                    // 機体のアドレス (37からの連番)
final String[] portNames = {"COM6", "COM5", "COM13"};    // 各機体とつながるポート (環境に合わせて指定)

Serial[] ports = new Serial[3];            // 開けなかったポートは null のまま
boolean[] sof_f = {false, false, false};   // SoF(Start of flame) を発見したかどうかのフラグ (ポートごと)
int[] sentTime = {0,0,0};                  // 最後に要求を送った時刻 (ポートごと)
final int timeOut = 1000;
final int frameLen = 15;                   // 'H'より後のバイト数 (アドレス1 + 種別1 + データ13)

int[] mode = {0,0,0};
int green, red, blue;
int[] green_p = {0,0,0};
int[] red_p = {0,0,0};
int[] blue_p = {0,0,0};

int[] color_p = {0,0,0};
int[] distance_p = {0,0,0};
int[] pitch_p = {0,0,0};
int[] roll_p = {0,0,0};
int[] yaw_p = {0,0,0};
int[] isStacking_p = {0,0,0};

void setup() {
  size(1200, 600 , P3D);
  pixelDensity(1); // 高解像度の画面で自動的に2倍表示になるのを防ぐ
  background(255);
  println(Serial.list()); // 使えるポートの一覧
  for (int i = 0; i < ports.length; i++) {
    openPort(i);
  }
}

// i番目の機体のポートを開いて、最初の要求を送る
void openPort(int i) {
  try {
    ports[i] = new Serial(this, portNames[i], 9600);
  } catch (RuntimeException e) { // 1つ開けなくても残りは動かす
    println(portNames[i] + " を開けません: " + e.getMessage());
    return;
  }
  send_request(i);
}

void draw() {
  background(255);
  ortho(); // 平行投影にして、画面上の位置によって3Dの見え方が変わらないようにする

  drawWindow(0 , 0 , 37);
  drawWindow(600 , 0 , 38);
  drawWindow(0 , 300 , 39);

  checkTimeout();
}

void drawWindow(int x , int y , int address)
{
  int idx = address - 37;
  int w = x + _w;
  int h = y + _h;
  pushStyle(); // 色や文字サイズの設定を保存
  stroke(0);
  noFill();
  rect(x, y, _w, _h);
  //rect(w-250, y, 250, 250);
  textSize(50);
  fill(0);
  text("Num.", x+20, y+40); text(str(address), x+150, y+40);
  textSize(20);
  text(portNames[idx] + (ports[idx] == null ? " (open failed)" : ""), x+20, y+75);
  textSize(50);
  text("mode: ", 20+x, h-10); text(lookup(modeToStr, mode[idx]), x+170, h-10);
  String rgbText = "R:"+str(red_p[idx])+"G:"+str(green_p[idx])+"B:"+str(blue_p[idx]);
  text(rgbText, 20+x, h-60);
  noFill();
  textSize(20);
  text("color: "+lookup(colorToStr, color_p[idx]), 20+x, h-180);
  text("distance: "+str(distance_p[idx])+" cm", x+20, h-160);
  //text("color: "+str(color_p), 20, height-180);
  text("pitch: "+str(pitch_p[idx])+"°  roll: "+str(roll_p[idx])+"°  yaw: "+str(yaw_p[idx])+"°", 20+x, h-140);
  if (isStacking_p[idx] == 1){
    fill(255,0,0);
    text("stacking!!!", 20+x, h-120);
    fill(0);
  }
  else {
    text("not stacking", 20+x, h-120);
  }
  fill(red_p[idx],green_p[idx],blue_p[idx]);
  rect(w-250-100, y, 100, 100);
  
  stroke(255);
  pushMatrix(); // 座標系を保存
  translate(x+470, y+130, 0); // ウィンドウ内の右側に3Dモデルを配置
  scale(0.4);                 // ウィンドウに収まる大きさに縮小
  rotateX(radians(-30));
  rotateY(radians(135));

  strokeWeight(2); // 1pxだと線が欠けて見えるので太くする
  drawAxis();
  //rotateX(radians((float)pitch_p[idx]));
  rotateY(- radians((float)yaw_p[idx]-270));
  fill(255);
  stroke(0);
  box(100,100,400);

  popMatrix(); // 座標系を元に戻す
  popStyle();  // 色や文字サイズの設定を元に戻す
}

void keyPressed() { // keyが押されると呼ばれる関数
  if (key == 's') {
    noLoop(); // draw()の繰返し処理を停止
  } else if (key == 'c') {
    background(255); // draw()の繰返し処理を再開
    loop();
  }
}

int receiveData(Serial p , int address)
{
  //if (p.available() < 13){
  //  return 0;
  //}
  
  int idx = address - 37;
 
  mode[idx] =  p.read();
  red_p[idx] =  p.read();
  green_p[idx] = p.read();
  blue_p[idx] =  p.read();
  color_p[idx] = p.read();
  distance_p[idx] = p.read();
  pitch_p[idx] = cnv(read2byte(p));
  roll_p[idx] = cnv(read2byte(p));
  yaw_p[idx] = cnv(read2byte(p));
  isStacking_p[idx] = p.read();

  print(" RGB = ");
  println(red, green, blue);
  print(" color =");
  println(color_p);
  print(" distance =");
  println(distance_p);
  print(" attitude =");
  println(pitch_p,roll_p,yaw_p);
  print(" isStacking =");      
  println(isStacking_p);
  return 13;
}



int receiveStr(Serial p)
{
  int l = p.available();
  int received = 0;
  
  //for (;l > 0; l--){
  //  ;
  //}
  return 0;
}

// 通信方式2
final int basicLen = 2; // Hの後ろのヘッダ(アドレス, パケット種別)のバイト数
public synchronized void serialEvent(Serial p) {

  int i = portIndex(p); // どの機体のポートか
  if (i < 0) return;
  boolean bod_f = false; // 1組のデータ(block of data)が得られたか？

  while (p.available() > 0) { // 受信バッファ内にデータがある場合
    if (sof_f[i] == false) { // SoFを発見していない場合
      if (p.read() == 'H') { // SoF(Start of Frame)の検査
        sof_f[i] = true; // SoFの発見
      }
      continue;
    }
    if (p.available() < frameLen) break; // 1組分がそろうまで待つ

    // このポートの機体のデータ以外 (デバッグ用の文字列など) は読み飛ばす
    if (p.read() != addresses[i] || p.read() != 1) { // 1 は PacketType::Data
      sof_f[i] = false;
      continue;
    }
    receiveData(p, addresses[i]);
    bod_f = true; // 1組のデータを読み込んだ
    sof_f[i] = false; // 1組のデータを読み取ったのでSoFの発見をクリア
  }
  if (bod_f == true) // 1組のデータを読み込んだので
    send_request(i); // 同じ機体に次のデータ送信要求を送信
}

// ポートに対応する番号を返す (見つからなければ -1)
int portIndex(Serial p){
  for (int i = 0; i < ports.length; i++) {
    if (ports[i] == p) return i;
  }
  return -1;
}

// i番目の機体に、対応するポートからデータ送信要求を送る
void send_request(int i){
  ports[i].write('H');
  ports[i].write(addresses[i]);
  ports[i].write(1);
  sentTime[i] = millis();
}

// 一定時間返事がないポートには、要求を送り直す
synchronized void checkTimeout(){
  for (int i = 0; i < ports.length; i++) {
    if (ports[i] == null || millis() - sentTime[i] < timeOut) continue;
    println(portNames[i] + " (" + addresses[i] + ") から応答なし. 再送信");
    ports[i].clear();  // 途中まで届いたデータは捨てる
    sof_f[i] = false;
    send_request(i);
  }
}

/**
* シリアルポートから2バイト読み取り,
* 16ビットの整数を返す
*/
int read2byte(Serial p){
  int high = p.read();  //上位8ビット受信
  int low = p.read();  //下位8ビット受信
  
  //2つのビット列を連結して返す
  return (high << 8 ) + low;
}

int cnv(int x)
{
  if (x >= 32768){
    return x-65535; 
  }
  return x;
}

void drawAxis()
{
  //X軸
  stroke(255,0,0);
  beginShape();
  vertex(0,0,0);
  vertex(-300,0, 0);
  vertex(-300,0, 0);
  vertex(0,0, 0);
  endShape();
  //X軸の文字[E]
  stroke(255,0,0);
  beginShape();
  vertex(-310,0,0);
  vertex(-330,0, 0);
  vertex(-330,0, 0);
  vertex(-310,0, 0);
  endShape();
  stroke(255,0,0);
  beginShape();
  vertex(-310,0,0);
  vertex(-310,0, -10);
  vertex(-310,0, -10);
  vertex(-310,0, 0);
  endShape();
  stroke(255,0,0);
  beginShape();
  vertex(-320,0,0);
  vertex(-320,0, -10);
  vertex(-320,0, -10);
  vertex(-320,0, 0);
  endShape();
  stroke(255,0,0);
  beginShape();
  vertex(-330,0,0);
  vertex(-330,0, -10);
  vertex(-330,0, -10);
  vertex(-330,0, 0);
  endShape();
  //Y軸
  stroke(0,255,0);
  beginShape();
  vertex(0,0,0);
  vertex(0,-300, 0);
  vertex(0,-300, 0);
  vertex(0,0, 0);
  endShape();
  
  //Z軸
  stroke(0,0,255);
  beginShape();
  vertex(0,0,0);
  vertex(0,0, 300);
  vertex(0,0, 300);
  vertex(0,0, 0);
  endShape();
  //Z軸の文字[N]
  beginShape();
  vertex(-10,0,310);
  vertex(-10,0, 330);
  vertex(-10,0, 330);
  vertex(-10,0, 310);
  endShape();
  beginShape();
  vertex(10,0,310);
  vertex(10,0, 330);
  vertex(10,0, 330);
  vertex(10,0, 310);
  endShape();
  beginShape();
  vertex(-10,0,310);
  vertex(10,0, 330);
  vertex(10,0, 330);
  vertex(-10,0, 310);
  endShape();
}
