#include "mqtt.h"
#include "leds.h"
#include "../config.h"

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>

static WiFiClientSecure tls;
static PubSubClient client(tls);

static unsigned long lastAttempt = 0;
static unsigned long lastPublish = 0;

static String topicFor(const char* suffix) {
  return String(KQ_MQTT_PREFIX) + "/" + suffix;
}

static void publishStateNow() {
  if (!client.connected()) {
    return;
  }

  String state = ledsStateJson();
  client.publish(topicFor("state").c_str(), state.c_str(), true);
}

static void onMessage(char* topic, byte* payload, unsigned int length) {
  String t(topic);

  if (t.endsWith("/get")) {
    publishStateNow();
    return;
  }

  if (!t.endsWith("/set")) {
    return;
  }

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, payload, length);
  if (err) {
    Serial.printf("MQTT: JSON error: %s\n", err.c_str());
    return;
  }

  if (doc["all"].is<bool>()) {
    ledsSetAll(doc["all"].as<bool>());
    return;
  }

  int led = doc["led"] | 0;
  if (led < 1 || led > KQ_LED_COUNT) {
    Serial.printf("MQTT: bad led index: %d\n", led);
    return;
  }

  bool on = doc["on"] | false;
  ledsSet((uint8_t)(led - 1), on);

  Serial.printf("MQTT: LED %d -> %s\n", led, on ? "ON" : "OFF");
}

static void connectBroker() {
  String mac = WiFi.macAddress();
  mac.replace(":", "");
  String clientId = "kqesp-" + mac.substring(mac.length() - 6);

  String onlineTopic = topicFor("online");

  Serial.printf("MQTT: connecting to %s:%d as %s\n", KQ_MQTT_HOST, KQ_MQTT_PORT, clientId.c_str());

  bool ok = client.connect(
      clientId.c_str(),
      nullptr,
      nullptr,
      onlineTopic.c_str(),
      0,
      true,
      "offline");

  if (!ok) {
    Serial.printf("MQTT: connect failed, rc=%d\n", client.state());
    return;
  }

  Serial.println("MQTT: connected");
  client.publish(onlineTopic.c_str(), "online", true);
  client.subscribe(topicFor("set").c_str());
  client.subscribe(topicFor("get").c_str());

  publishStateNow();
  lastPublish = millis();
}

void mqttBegin() {
  tls.setInsecure();
  tls.setTimeout(10);

  client.setServer(KQ_MQTT_HOST, KQ_MQTT_PORT);
  client.setCallback(onMessage);
  client.setBufferSize(512);
  client.setKeepAlive(30);
  client.setSocketTimeout(10);
}

void mqttLoop() {
  if (WiFi.status() != WL_CONNECTED) {
    return;
  }

  if (!client.connected()) {
    unsigned long now = millis();
    if (now - lastAttempt >= 5000) {
      lastAttempt = now;
      connectBroker();
    }
    return;
  }

  client.loop();

  if (millis() - lastPublish >= 30000) {
    lastPublish = millis();
    publishStateNow();
  }
}

void mqttPublishState() {
  publishStateNow();
}

bool mqttConnected() {
  return client.connected();
}
