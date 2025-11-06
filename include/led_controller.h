#pragma once

#include <Arduino.h>
#include <Adafruit_NeoPixel.h>

class LEDController {
public:
  // コンストラクタ
  LEDController(uint8_t pin = 17, uint16_t count = 100);
  
  // 初期化
  bool begin();
  
  // 基本制御
  void clear();
  void show();
  void setBrightness(uint8_t brightness);
  
  // パターン実行
  void executePattern(int gesture_class);
  
  // 継続的パターン実行
  void startContinuousPattern(int gesture_class);
  void updateContinuousPattern();
  void stopContinuousPattern();
  
  // 追加パターンID（連続パターン用）
  // 3: gradation（両端→中心に向けた明度グラデーション）
  // 4: breath（呼吸：既存の呼吸を別IDで定義）
  // 5: strong（全LEDを力強く点灯）
  
  // 個別パターン関数
  void colorWipe(uint32_t color, uint8_t wait = 50);
  void rippleEffect(uint32_t color, uint8_t wait = 30);
  void rainbowEffect(uint8_t wait = 20);
  void alternatingSections(uint32_t color1, uint32_t color2, uint8_t wait = 200, uint8_t cycles = 3);
  void breathingEffect(uint32_t color, uint8_t cycles = 2);
  void fillAll(uint32_t color);
  void fillUserColor();
  
  // セクション制御
  void colorWipeSection(uint32_t color, uint8_t wait, uint16_t start, uint16_t end);
  void colorWipeSection1(uint32_t color, uint8_t wait = 50);
  void colorWipeSection2(uint32_t color, uint8_t wait = 50);
  
  // ユーティリティ
  uint32_t color(uint8_t r, uint8_t g, uint8_t b);
  uint32_t wheel(byte wheelPos);
  
  // 外部入力色（ユーザ色）設定
  void setUserColor(uint8_t r, uint8_t g, uint8_t b);
  
private:
  Adafruit_NeoPixel strip;
  uint16_t ledCount;
  uint8_t ledPin;
  
  // 継続的パターン実行の状態管理
  int currentPattern = -1;
  unsigned long lastPatternUpdate = 0;
  uint8_t patternState = 0;  // パターン内の状態
  
  // セクション定義
  static const uint16_t SECTION1_START = 0;
  static const uint16_t SECTION1_END = 49;
  static const uint16_t SECTION2_START = 50;
  static const uint16_t SECTION2_END = 99;
  
  // 外部入力色（デフォルトは白）
  uint8_t userR = 255;
  uint8_t userG = 255;
  uint8_t userB = 255;
  
  // パターン実行の内部関数
  void executeWPattern();  // "W" - 波紋効果
  void executeOPattern();  // "O" - レインボー効果
  void executeLPattern();  // "L" - 呼吸効果
  
  // 継続的パターンの更新関数
  void updateWPattern();
  void updateOPattern();
  void updateLPattern();
  void updateGradationPattern();
  void updateBreathPattern();
  void updateStrongPattern();
};
