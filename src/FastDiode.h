#pragma once
#include <Arduino.h>
#if __has_include(<esp_arduino_version.h>)
#include <esp_arduino_version.h>
#endif

#define push(x) saveLED = x
#define pull(x) x = saveLED
#define MAX_COUNT 0xffffffff / 2

// LEDC 通道枚举，用于 PWM 控制。
enum ELEDChannel
{
  CHANNEL_0 = 0,
  CHANNEL_1 = 1,
  CHANNEL_2 = 2,
  CHANNEL_3 = 3,
  CHANNEL_4 = 4,
  CHANNEL_5 = 5,
  CHANNEL_6 = 6,
  CHANNEL_7 = 7,
#if defined(CONFIG_IDF_TARGET_ESP32)
  CHANNEL_8 = 8,
  CHANNEL_9 = 9,
  CHANNEL_10 = 10,
  CHANNEL_11 = 11,
  CHANNEL_12 = 12,
  CHANNEL_13 = 13,
  CHANNEL_14 = 14,
  CHANNEL_15 = 15,
#endif
};

// 引脚有效电平。
enum class EPinPolarity
{
  ACTIVE_LOW = false,
  ACTIVE_HIGH = true
};

// 灯效类型。
enum class EEffectType
{
  NONE = 0,
  STATIC,
  BLINK,
  FADE_IN,
  FADE_OUT,
  BREATHING
};

// 呼吸灯方向。
enum class EBreathDirection
{
  FADE_IN = false,
  FADE_OUT = true
};

struct LEDState
{
  EEffectType status = EEffectType::NONE;
  uint32_t totalDuration;
  uint32_t stepInterval;
  uint32_t repeatCount;
  uint8_t currentBrightness;
  uint16_t stepping;
  EBreathDirection direction = EBreathDirection::FADE_IN;
  uint8_t targetBrightness;
};

class FastDiode
{
private:
  uint8_t pin;
  uint8_t channel;
  TaskHandle_t taskHandle = NULL;
  LEDState notifyLED;
  LEDState saveLED;
  String name;
  EPinPolarity edge = EPinPolarity::ACTIVE_LOW;
  bool initialized = false;

  void task();
  bool waitForNotify(LEDState &led);
  bool sendNotify(EEffectType _status,
                  uint8_t _targetBrightness,
                  uint32_t _stepInterval,
                  uint32_t _totalDuration,
                  uint32_t _repeatCount);
  static void startTaskImpl(void *_this) { static_cast<FastDiode *>(_this)->task(); }

  // Arduino-ESP32 2.x/3.x LEDC API compatibility.
  void ledcInitCompat(uint32_t freq, uint8_t resolution)
  {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
    ledcAttachChannel(pin, freq, resolution, channel);
#else
    ledcSetup(channel, freq, resolution);
    ledcAttachPin(pin, channel);
#endif
  }

  void ledcWriteCompat(uint8_t brightness)
  {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
    ledcWrite(pin, brightness);
#else
    ledcWrite(channel, brightness);
#endif
  }

  void setBrightnessImpl(uint8_t brightness)
  {
    if (initialized)
      ledcWriteCompat(brightness);
    else
      analogWrite(pin, brightness);
  }

public:
  FastDiode(uint8_t _pin, EPinPolarity _edge = EPinPolarity::ACTIVE_HIGH, String _name = " ")
  {
    pin = _pin;
    edge = _edge;
    name = _name;
    pinMode(pin, OUTPUT);
    xTaskCreate(this->startTaskImpl, _name.c_str(), 1024 * 2, this, 1, &taskHandle);
    sendNotify(EEffectType::STATIC, 0, 0, 0, 0);
  }

  /// @brief 初始化
  /// @param _channel 通道
  /// @param freq PWM 频率
  /// @param resolution PWM 分辨率
  void init(ELEDChannel _channel, uint32_t freq = 5000, uint8_t resolution = 8)
  {
    initialized = true;
    channel = _channel;
    ledcInitCompat(freq, resolution);
  }

  /// @brief 开灯
  void open()
  {
    if (edge == EPinPolarity::ACTIVE_LOW)
      sendNotify(EEffectType::STATIC, 255, 0, 0, 0);
    else
      sendNotify(EEffectType::STATIC, 0, 0, 0, 0);
  }

  /// @brief 关灯
  void close()
  {
    if (edge == EPinPolarity::ACTIVE_LOW)
      sendNotify(EEffectType::STATIC, 0, 0, 0, 0);
    else
      sendNotify(EEffectType::STATIC, 255, 0, 0, 0);
  }

  /// @brief 设置亮度 0~255
  void setBrightness(uint8_t brightness)
  {
    sendNotify(EEffectType::STATIC, brightness, 0, 0, 0);
  }

  /// @brief 闪烁
  /// @param time 闪烁间隔
  /// @param repeatCount 闪烁次数
  /// @param brightness 闪烁亮度
  void flickering(uint32_t time, uint32_t repeatCount = MAX_COUNT, uint8_t brightness = 255)
  {
    sendNotify(EEffectType::BLINK, brightness, time, 0, repeatCount);
  }

  /// @brief 渐亮
  /// @param time 持续时间
  /// @param brightness 目标亮度
  void fodeOn(uint32_t time, uint8_t brightness = 255)
  {
    sendNotify(EEffectType::FADE_IN, brightness, 0, time, 0);
  }

  /// @brief 渐暗
  /// @param time 持续时间
  /// @param brightness 起始亮度
  void fodeOff(uint32_t time, uint8_t brightness = 255)
  {
    sendNotify(EEffectType::FADE_OUT, brightness, 0, time, 0);
  }

  /// @brief 呼吸灯
  /// @param time 单次呼吸周期
  /// @param brightness 最大亮度
  void breathing(uint32_t time, uint8_t brightness = 255)
  {
    sendNotify(EEffectType::BREATHING, brightness, 0, time, 0);
  }
};
