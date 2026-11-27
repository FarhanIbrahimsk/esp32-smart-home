// ============================================================================
//  Smart Home Node - starter template (ESP32 WROOM-32, Arduino core 3.x)
//
//  Every node runs this same file. Wi-Fi, MQTT, reconnects, and the online/
//  offline status are handled for you. You only edit the section marked
//  "YOUR NODE". Put your Wi-Fi + broker details in secrets.h (copy
//  secrets.example.h -> secrets.h; secrets.h is gitignored).
//
//  Library needed: PubSubClient (Nick O'Leary) - Library Manager.
//  Board: "ESP32 Dev Module".
//
//  MQTT topics (NODE_ID = "led", "fan", "sensor", ...):
//    home/<NODE_ID>/set     <- commands to this node (you handle these)
//    home/<NODE_ID>/state   -> what this node reports back (retained)
//    home/<NODE_ID>/status  -> "online" / "offline" (automatic, retained)
//    home/<NODE_ID>/ping    <- any payload; echoed to home/<NODE_ID>/pong
//                              (used by the hub to measure round-trip latency)
// ============================================================================

#include <WiFi.h>
#include <PubSubClient.h>
#include "secrets.h"   // WIFI_SSID, WIFI_PASS, MQTT_HOST, MQTT_PORT

// ############################################################################
// ##########################   YOUR NODE: START   ############################
// ##  Change only things between START and END.                            ##
// ############################################################################

#define NODE_ID "demo"         // unique per node: "led", "fan", "sensor", "relay"

const int LED_PIN = 2;          // onboard blue LED on most WROOM-32 dev boards

// Runs once after boot. Set pin modes, attach PWM, init sensors.
void nodeSetup() {
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);
}

// Runs every time a message arrives on home/<NODE_ID>/set.
// `cmd` is the payload as text, e.g. "ON", "OFF", "TOGGLE", "128".
// Call publishState(...) to tell the dashboard what you did.
void nodeHandleCommand(const String& cmd) {
  if (cmd == "ON") {
    digitalWrite(LED_PIN, HIGH);
  } else if (cmd == "OFF") {
    digitalWrite(LED_PIN, LOW);
  } else if (cmd == "TOGGLE") {
    digitalWrite(LED_PIN, !digitalRead(LED_PIN));
  } else {
    Serial.printf("Unknown command: %s\n", cmd.c_str());
    return;
  }
  publishState(digitalRead(LED_PIN) ? "ON" : "OFF");
}

// Runs over and over. Keep it fast: no delay() longer than a few ms.
// For periodic work (read a sensor every 2 s) use the millis() pattern below.
void nodeLoop() {
  // static unsigned long last = 0;
  // if (millis() - last >= 2000) {
  //   last = millis();
  //   float t = readTemperature();
  //   publishState(String(t, 1));
  // }
}

// ############################################################################
// ##########################   YOUR NODE: END   ##############################
// ##  Don't edit below unless you know why.                                ##
// ############################################################################

const String TOPIC_BASE   = String("home/") + NODE_ID;
const String TOPIC_SET    = TOPIC_BASE + "/set";
const String TOPIC_STATE  = TOPIC_BASE + "/state";
const String TOPIC_STATUS = TOPIC_BASE + "/status";
const String TOPIC_PING   = TOPIC_BASE + "/ping";
const String TOPIC_PONG   = TOPIC_BASE + "/pong";

WiFiClient   wifiClient;
PubSubClient mqtt(wifiClient);

unsigned long lastWifiTry = 0;
unsigned long lastMqttTry = 0;

void publishState(const String& value) {
  mqtt.publish(TOPIC_STATE.c_str(), value.c_str(), true);  // retained
  Serial.printf("state -> %s\n", value.c_str());
}

void onMessage(char* topic, byte* payload, unsigned int len) {
  String msg;
  msg.reserve(len);
  for (unsigned int i = 0; i < len; i++) msg += (char)payload[i];
  msg.trim();

  if (TOPIC_PING == topic) {
    mqtt.publish(TOPIC_PONG.c_str(), msg.c_str());
    return;
  }
  Serial.printf("cmd <- %s\n", msg.c_str());
  nodeHandleCommand(msg);
}

void ensureWifi() {
  if (WiFi.status() == WL_CONNECTED) return;
  if (millis() - lastWifiTry < 5000 && lastWifiTry != 0) return;
  lastWifiTry = millis();
  Serial.printf("Wi-Fi: connecting to %s ...\n", WIFI_SSID);
  WiFi.disconnect();
  WiFi.begin(WIFI_SSID, WIFI_PASS);
}

void ensureMqtt() {
  if (WiFi.status() != WL_CONNECTED || mqtt.connected()) return;
  if (millis() - lastMqttTry < 3000 && lastMqttTry != 0) return;
  lastMqttTry = millis();

  String clientId = String("node-") + NODE_ID + "-" + String((uint32_t)ESP.getEfuseMac(), HEX);
  Serial.printf("MQTT: connecting to %s:%d ...\n", MQTT_HOST, MQTT_PORT);

  // Last will: if this node drops off, the broker publishes "offline" for it.
  if (mqtt.connect(clientId.c_str(), TOPIC_STATUS.c_str(), 1, true, "offline")) {
    Serial.println("MQTT: connected");
    mqtt.publish(TOPIC_STATUS.c_str(), "online", true);
    mqtt.subscribe(TOPIC_SET.c_str());
    mqtt.subscribe(TOPIC_PING.c_str());
  } else {
    Serial.printf("MQTT: failed, rc=%d (retrying)\n", mqtt.state());
  }
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.printf("\n== node '%s' booting ==\n", NODE_ID);

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setCallback(onMessage);

  nodeSetup();
}

void loop() {
  ensureWifi();
  ensureMqtt();
  mqtt.loop();
  nodeLoop();
}
