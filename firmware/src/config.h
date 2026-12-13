#pragma once

#define KQ_VERSION "0.6.0"

#define LED_PIN 2
#define PWM_FREQUENCY 5000
#define PWM_RESOLUTION 8

// Four external LEDs (active HIGH, one 220-330 Ohm resistor per LED).
#define KQ_LED_COUNT 4
#define KQ_LED_PIN_1 4
#define KQ_LED_PIN_2 13
#define KQ_LED_PIN_3 18
#define KQ_LED_PIN_4 19

// Public MQTT bridge used by the GitHub Pages control panel.
// This is a shared demo broker: anyone who knows the topic can switch the LEDs.
// Replace the whole prefix in both config.h and control/config.js for a private setup.
#define KQ_MQTT_HOST "broker.hivemq.com"
#define KQ_MQTT_PORT 8883
#define KQ_MQTT_PREFIX "kqesp/7c4e9a2f1b6d"

#define BTN_UP_PIN 5
#define BTN_DOWN_PIN 6
#define BTN_OK_PIN 7
#define BTN_BACK_PIN 8

#define DISPLAY_WIDTH 240
#define DISPLAY_HEIGHT 240

#if __has_include(<Adafruit_ST7789.h>)
#define KQ_MENU 1
#endif
