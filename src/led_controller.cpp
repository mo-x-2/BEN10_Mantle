#include "led_controller.h"

LEDController::LEDController(uint8_t pin, uint16_t count) 
  : strip(count, pin, NEO_GRB + NEO_KHZ800), ledCount(count), ledPin(pin) {
}

bool LEDController::begin() {
  strip.begin();
  strip.setBrightness(80);  // 安全な明度
  strip.show();
  return true;
}

void LEDController::clear() {
  for(uint16_t i = 0; i < ledCount; i++) {
    strip.setPixelColor(i, 0);
  }
  strip.show();
}

void LEDController::show() {
  strip.show();
}

void LEDController::setBrightness(uint8_t brightness) {
  strip.setBrightness(brightness);
}

void LEDController::setUserColor(uint8_t r, uint8_t g, uint8_t b) {
  userR = r;
  userG = g;
  userB = b;
}

void LEDController::executePattern(int gesture_class) {
  Serial.printf("Executing LED pattern for gesture class: %d\n", gesture_class);
  
  switch(gesture_class) {
    case 0: // "W"
      executeWPattern();
      break;
    case 1: // "O"
      executeOPattern();
      break;
    case 2: // "L"
      executeLPattern();
      break;
    default:
      Serial.println("Unknown gesture class, clearing LEDs");
      clear();
      break;
  }
}

void LEDController::startContinuousPattern(int gesture_class) {
  if (gesture_class != currentPattern) {
    currentPattern = gesture_class;
    patternState = 0;
    lastPatternUpdate = millis();
    Serial.printf("Starting continuous pattern for gesture class: %d\n", gesture_class);
  }
}

void LEDController::updateContinuousPattern() {
  if (currentPattern == -1) return;
  
  unsigned long now = millis();
  if (now - lastPatternUpdate < 50) return;  // 20fps更新
  lastPatternUpdate = now;
  
  switch(currentPattern) {
    case 0: // "W"
      updateWPattern();
      break;
    case 1: // "O"
      updateOPattern();
      break;
    case 2: // "L"
      updateLPattern();
      break;
    case 3: // gradation（両端→中心に向けて減衰）
      updateGradationPattern();
      break;
    case 4: // breath（別IDでの呼吸）
      updateBreathPattern();
      break;
    case 5: // strong（力強い常時点灯）
      updateStrongPattern();
      break;
  }
}

void LEDController::stopContinuousPattern() {
  currentPattern = -1;
  patternState = 0;
  clear();
  Serial.println("Stopped continuous pattern");
}

void LEDController::executeWPattern() {
  Serial.println("Executing W pattern: Ripple effect (user color)");
  rippleEffect(color(userR, userG, userB), 30);
}

void LEDController::executeOPattern() {
  Serial.println("Executing O pattern: Alternating halves (user color)");
  // 初回実行時に状態をリセット
  patternState = 0;
}

void LEDController::executeLPattern() {
  Serial.println("Executing L pattern: Breathing effect (red)");
  breathingEffect(color(255, 0, 0), 2);
}

// 継続的パターンの更新関数
void LEDController::updateWPattern() {
  // 波紋効果の継続実行
  static uint16_t ripplePos = 0;
  static bool expanding = true;
  
  clear();
  
  if (expanding) {
    // 中央から外側へ
    for(uint16_t i = 0; i <= ripplePos; i++) {
      uint16_t center = ledCount / 2;
      if (center + i < ledCount) strip.setPixelColor(center + i, color(userR, userG, userB));
      if (center - i < ledCount && i > 0) strip.setPixelColor(center - i, color(userR, userG, userB));
    }
    ripplePos++;
    if (ripplePos >= ledCount / 2) {
      expanding = false;
      ripplePos = ledCount / 2 - 1;
    }
  } else {
    // 外側から中央へ
    for(uint16_t i = 0; i <= ripplePos; i++) {
      uint16_t center = ledCount / 2;
      if (center + i < ledCount) strip.setPixelColor(center + i, color(userR, userG, userB));
      if (center - i < ledCount && i > 0) strip.setPixelColor(center - i, color(userR, userG, userB));
    }
    ripplePos--;
    if (ripplePos == 0) {
      expanding = true;
    }
  }
  
  strip.show();
}

void LEDController::updateOPattern() {
  // ユーザ色で左右セクションの交互点滅（識別性重視）
  static uint8_t holdCounter = 0;   // 点灯保持フレーム数
  static bool firstHalfOn = false;  // 左半分(0..49)が点灯中かどうか

  // 約 50ms x 6 ≒ 300ms 間隔で切替
  if (++holdCounter >= 6) {
    holdCounter = 0;
    firstHalfOn = !firstHalfOn;
  }

  // 左半分と右半分を交互にユーザ色で点灯
  for (uint16_t i = 0; i < ledCount; i++) {
    bool isFirstHalf = (i < ledCount / 2);
    bool on = (isFirstHalf == firstHalfOn);
    if (on) {
      strip.setPixelColor(i, color(userR, userG, userB));
    } else {
      strip.setPixelColor(i, 0);
    }
  }
  strip.show();
}

void LEDController::updateLPattern() {
  // 呼吸効果の継続実行
  static uint8_t brightness = 0;
  static bool increasing = true;
  
  if (increasing) {
    brightness += 2;
    if (brightness >= 255) {
      brightness = 255;
      increasing = false;
    }
  } else {
    brightness -= 2;
    if (brightness <= 0) {
      brightness = 0;
      increasing = true;
    }
  }
  
  strip.setBrightness(brightness);
  for(uint16_t i = 0; i < ledCount; i++) {
    strip.setPixelColor(i, color(userR, userG, userB));
  }
  strip.show();
}

void LEDController::updateGradationPattern() {
  // 両端(1,ledCount)が最も明るく、中心(約50)へ向けて減衰する明度グラデーション
  // 色は userR/G/B を用いる
  const uint8_t baseR = userR;
  const uint8_t baseG = userG;
  const uint8_t baseB = userB;

  // 中心は 50（1-index）想定。0-indexの配列では i(0..ledCount-1) → pos = i+1
  const float center = 50.0f;
  const float maxDist = 49.0f; // 1..100 の端から中心(50)までの最大距離

  for (uint16_t i = 0; i < ledCount; i++) {
    float pos = static_cast<float>(i + 1);
    float dist = fabsf(pos - center); // 0..49
    float intensity = dist / maxDist; // 端で1.0、中心で0.0
    uint8_t r = static_cast<uint8_t>(baseR * intensity);
    uint8_t g = static_cast<uint8_t>(baseG * intensity);
    uint8_t b = static_cast<uint8_t>(baseB * intensity);
    strip.setPixelColor(i, color(r, g, b));
  }
  strip.show();
}

void LEDController::updateBreathPattern() {
  // ユーザ色での呼吸効果
  static uint8_t brightness = 0;
  static bool increasing = true;
  if (increasing) {
    brightness += 2;
    if (brightness >= 255) {
      brightness = 255;
      increasing = false;
    }
  } else {
    brightness -= 2;
    if (brightness <= 0) {
      brightness = 0;
      increasing = true;
    }
  }
  strip.setBrightness(brightness);
  for (uint16_t i = 0; i < ledCount; i++) {
    strip.setPixelColor(i, color(userR, userG, userB));
  }
  strip.show();
}

void LEDController::updateStrongPattern() {
  // 力強く点灯：最大明度で全LEDをユーザ色点灯（連続）
  strip.setBrightness(255);
  for (uint16_t i = 0; i < ledCount; i++) {
    strip.setPixelColor(i, color(userR, userG, userB));
  }
  strip.show();
}

void LEDController::colorWipe(uint32_t color, uint8_t wait) {
  for(uint16_t i = 0; i < ledCount; i++) {
    strip.setPixelColor(i, color);
    strip.show();
    delay(wait);
  }
}

void LEDController::rippleEffect(uint32_t color, uint8_t wait) {
  uint16_t center = ledCount / 2;
  
  for(uint16_t i = 0; i < center; i++) {
    // 中央から外側へ
    strip.setPixelColor(center + i, color);
    strip.setPixelColor(center - i, color);
    strip.show();
    delay(wait);
    
    // 前のLEDを消灯
    if(i > 0) {
      strip.setPixelColor(center + i - 1, 0);
      strip.setPixelColor(center - i + 1, 0);
    }
  }
}

void LEDController::rainbowEffect(uint8_t wait) {
  uint16_t i, j;
  
  for(j = 0; j < 256; j++) {
    for(i = 0; i < ledCount; i++) {
      strip.setPixelColor(i, wheel((i + j) & 255));
    }
    strip.show();
    delay(wait);
  }
}

void LEDController::alternatingSections(uint32_t color1, uint32_t color2, uint8_t wait, uint8_t cycles) {
  for(uint8_t cycle = 0; cycle < cycles; cycle++) {
    // セクション1を点灯、セクション2を消灯
    colorWipeSection1(color1, 0);
    colorWipeSection2(0, 0);
    strip.show();
    delay(wait);
    
    // セクション2を点灯、セクション1を消灯
    colorWipeSection1(0, 0);
    colorWipeSection2(color2, 0);
    strip.show();
    delay(wait);
  }
}

void LEDController::breathingEffect(uint32_t color, uint8_t cycles) {
  uint8_t originalBrightness = strip.getBrightness();
  
  for(uint8_t cycle = 0; cycle < cycles; cycle++) {
    // 明度を上げる
    for(uint8_t brightness = 0; brightness < 255; brightness += 5) {
      strip.setBrightness(brightness);
      for(uint16_t i = 0; i < ledCount; i++) {
        strip.setPixelColor(i, color);
      }
      strip.show();
      delay(20);
    }
    
    // 明度を下げる
    for(uint8_t brightness = 255; brightness > 0; brightness -= 5) {
      strip.setBrightness(brightness);
      for(uint16_t i = 0; i < ledCount; i++) {
        strip.setPixelColor(i, color);
      }
      strip.show();
      delay(20);
    }
  }
  
  strip.setBrightness(originalBrightness); // 明度を元に戻す
}

void LEDController::fillAll(uint32_t c) {
  for (uint16_t i = 0; i < ledCount; i++) {
    strip.setPixelColor(i, c);
  }
  strip.show();
}

void LEDController::fillUserColor() {
  fillAll(color(userR, userG, userB));
}

void LEDController::colorWipeSection(uint32_t color, uint8_t wait, uint16_t start, uint16_t end) {
  for(uint16_t i = start; i <= end; i++) {
    strip.setPixelColor(i, color);
    strip.show();
    delay(wait);
  }
}

void LEDController::colorWipeSection1(uint32_t color, uint8_t wait) {
  colorWipeSection(color, wait, SECTION1_START, SECTION1_END);
}

void LEDController::colorWipeSection2(uint32_t color, uint8_t wait) {
  colorWipeSection(color, wait, SECTION2_START, SECTION2_END);
}

uint32_t LEDController::color(uint8_t r, uint8_t g, uint8_t b) {
  return strip.Color(r, g, b);
}

uint32_t LEDController::wheel(byte wheelPos) {
  wheelPos = 255 - wheelPos;
  if(wheelPos < 85) {
    return strip.Color(255 - wheelPos * 3, 0, wheelPos * 3);
  }
  if(wheelPos < 170) {
    wheelPos -= 85;
    return strip.Color(0, wheelPos * 3, 255 - wheelPos * 3);
  }
  wheelPos -= 170;
  return strip.Color(wheelPos * 3, 255 - wheelPos * 3, 0);
}
