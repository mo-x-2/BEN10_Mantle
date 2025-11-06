#include <Arduino.h>
#include "led_controller.h"
#include "BluetoothSerial.h"

// ML/IMU関連は使用しない

// LED制御オブジェクト
LEDController ledController(17, 100);  // GPIO17, 100個のLED
BluetoothSerial BTClient;               // Bluetooth クライアント

// 受信モーションの状態管理（Nは無視し、最後に受けたW/O/Lを継続）
int g_last_gesture = -1;

// 手動比較/デモ用フラグ
bool g_manual_override = false;   // true の間はML推論での切替を停止
bool g_demo_mode = false;         // true の間は定期的に全パターンを巡回
unsigned long g_last_demo_switch = 0;
const unsigned long kDemoIntervalMs = 4000; // 4秒ごとに次のパターンへ
int g_demo_index = 0;             // 0..5 を巡回（既存3種+追加3種）

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("=== Combo Project: MagicWand + LEDTape Integration ===");

  // LED初期化
  if (!ledController.begin()) {
    Serial.println("LED Controller init failed");
    while (true) delay(1000);
  }
  Serial.println("LED Controller ready");

  // Bluetooth クライアント開始
  BTClient.begin("ESP32_Client", true);
  if (!BTClient.connect("ESP32_Server")) {
    Serial.println("BT: Failed to connect to ESP32_Server");
  } else {
    Serial.println("BT: Connected to ESP32_Server");
  }

  // MLは使用しない

  // 初期LEDテスト
  Serial.println("Running initial LED test...");
  ledController.colorWipe(ledController.color(255, 0, 0), 50);  // 赤
  delay(500);
  ledController.colorWipe(ledController.color(0, 255, 0), 50);  // 緑
  delay(500);
  ledController.colorWipe(ledController.color(0, 0, 255), 50);  // 青
  delay(500);
  ledController.clear();
  
  Serial.println("=== Setup Complete - Ready for Gesture Recognition ===");
  Serial.println("Bluetooth Format: G:<W|O|L|N>;S:<0|1|2|3>");
  Serial.println("  G: Gesture (W=Wave, O=Circle, L=Line, N=None)");
  Serial.println("  S: SymbolIndex (0=Blue, 1=Red, 2=Green, 3=Yellow)");
  Serial.println("Gesture Patterns (via BT):");
  Serial.println("  0: W - Continuous ripple effect");
  Serial.println("  1: O - Continuous rainbow effect");
  Serial.println("  2: L - Continuous breathing effect (user color)");
  Serial.println("Manual Patterns:");
  Serial.println("  3: gradation - ends bright -> center dark (user color)");
  Serial.println("  4: breath    - breathing (user color, alt id)");
  Serial.println("  5: strong    - all LEDs strong (user color)");
  Serial.println("Serial Commands:");
  Serial.println("  pX : start pattern X (X=0..5), override ML");
  Serial.println("  s  : stop current pattern");
  Serial.println("  m  : disable manual override (resume ML)");
  Serial.println("  d  : toggle demo mode (cycle 0..5)");
  Serial.println("=====================================================");

  // 自動デモ開始（シリアル操作不要で一定間隔比較）
  g_demo_mode = false; // BT連携があるためデフォルトはOFF（必要なら 'd' でON）
  g_manual_override = true; // 外部制御を優先（ML停止）
}

// ML/IMUのサンプリングは未使用

void loop() {
  unsigned long now = millis();
  
  // LEDパターンの継続更新（高頻度）
  ledController.updateContinuousPattern();
  
  // Bluetooth 受信処理（形式: "G:<W|O|L|N>;S:<0|1|2|3>\n"）
  if (BTClient.connected()) {
    while (BTClient.available()) {
      String line = BTClient.readStringUntil('\n');
      line.trim();
      if (line.length() == 0) break;
      // 例: G:W;S:0  （G: ジェスチャー, S: symbolIndex 0-3）
      int gPos = line.indexOf("G:");
      int sPos = line.indexOf("S:");
      
      // ジェスチャー処理（W/O/Lでパターン開始、Nは無視）
      if (gPos != -1) {
        char gch = 'N';
        int semi = line.indexOf(';', gPos);
        if (semi == -1) semi = line.length();
        if (gPos + 2 < semi) gch = line.charAt(gPos + 2);
        
        // モーション切替（Nは無視して継続）
        int patternId = -2;
        if (gch == 'W') patternId = 0;
        else if (gch == 'O') patternId = 1;
        else if (gch == 'L') patternId = 2;
        else if (gch == 'N') patternId = -2; // 無視
        
        if (patternId >= 0) {
          g_manual_override = true;
          g_demo_mode = false;
          ledController.startContinuousPattern(patternId);
          Serial.printf("BT: gesture %c -> pattern %d\n", gch, patternId);
          g_last_gesture = patternId;
        }
      }
      
      // symbolIndex処理（0-3で色を決定）
      if (sPos != -1) {
        // S:<0|1|2|3>
        int end = line.indexOf(';', sPos);
        if (end == -1) end = line.length();
        int symbolIndex = line.substring(sPos + 2, end).toInt();
        
        // symbolIndexに基づいて色を設定
        uint8_t pr=0, pg=0, pb=0;
        if (symbolIndex == 0) {         // symbolIndex 0 → BLUE
          pr = 24; pg = 64; pb = 255;
        } else if (symbolIndex == 1) {  // symbolIndex 1 → RED
          pr = 255; pg = 32; pb = 16;
        } else if (symbolIndex == 2) {  // symbolIndex 2 → GREEN
          pr = 24; pg = 255; pb = 24;
        } else if (symbolIndex == 3) {  // symbolIndex 3 → YELLOW/WHITE
          pr = 255; pg = 200; pb = 64;
        } else {                         // デフォルト（BLUE）
          pr = 24; pg = 64; pb = 255;
        }
        
        ledController.setUserColor(pr, pg, pb);
        Serial.printf("BT: symbolIndex %d -> color (%d,%d,%d)\n", symbolIndex, pr, pg, pb);
      }
    }
  }
  
  // シリアル入力で手動操作
  while (Serial.available() > 0) {
    char c = Serial.read();
    if (c == 'p') {
      // 次の1文字を読む（0..5）
      while (!Serial.available()) { /* wait */ }
      char idc = Serial.read();
      int id = idc - '0';
      if (id >= 0 && id <= 5) {
        g_manual_override = true;
        g_demo_mode = false;
        ledController.startContinuousPattern(id);
        Serial.printf("Manual: start pattern %d\n", id);
      } else {
        Serial.println("Invalid pattern id. Use 0..5.");
      }
    } else if (c == 's') {
      ledController.stopContinuousPattern();
      Serial.println("Stopped pattern");
    } else if (c == 'm') {
      g_manual_override = false;
      g_demo_mode = false;
      Serial.println("Manual override disabled. ML resumes.");
    } else if (c == 'd') {
      g_demo_mode = !g_demo_mode;
      g_manual_override = g_demo_mode; // デモ中はML停止
      g_demo_index = 0;
      g_last_demo_switch = now - kDemoIntervalMs; // すぐ切替開始
      Serial.printf("Demo mode %s\n", g_demo_mode ? "ON" : "OFF");
    }
  }
  
  // デモモード：一定間隔で 0..5 を巡回
  if (g_demo_mode && now - g_last_demo_switch >= kDemoIntervalMs) {
    ledController.startContinuousPattern(g_demo_index);
    Serial.printf("Demo: pattern %d\n", g_demo_index);
    g_demo_index = (g_demo_index + 1) % 6; // 0..5
    g_last_demo_switch = now;
  }
  
  // ML/IMUは未使用
}
