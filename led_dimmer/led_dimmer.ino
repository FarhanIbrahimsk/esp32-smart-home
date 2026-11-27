// ============================================================================
//  Smart Home Node - LED dimmer (ESP32 WROOM-32, Arduino core 3.x)
//
//  Built from node_template; only the "YOUR NODE" section differs. Put your
//  Wi-Fi + broker details in secrets.h (copy secrets.example.h -> secrets.h;
//  secrets.h is gitignored).
//
//  Library needed: PubSubClient (Nick O'Leary) - Library Manager.
//  Board: "ESP32 Dev Module".
//
//  MQTT topics (NODE_ID = "led"):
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

// ============================================================================
//  Farhan's LED dimmer node (V1). Verified on hardware.
//
//  Wiring (IRLB8721, logic-level N-MOSFET, low-side switch), one color
//  channel of a 24V RGB strip:
//    GPIO 25 --220R--> Gate          Gate --10k--> GND (keeps it off at boot)
//    Source -> GND (24V supply GND AND ESP32 GND: common ground)
//    Drain  -> strip RED pin         strip VCC pin -> 24V supply "+"
//    Green and blue pins: not connected.
//    ESP32 powered by USB only. 24V never touches the ESP32.
//    This node has its own 24V adapter. Never join it to a 12V rail.
//
//  Commands on home/led/set:  "ON", "OFF", "TOGGLE", or "0".."255"
//  State on home/led/state:   brightness 0..255
//
//  Uses the Arduino-ESP32 core 3.x LEDC API (ledcAttach / ledcWrite on the
//  pin). On core 2.x it's ledcSetup + ledcAttachPin + ledcWrite(channel).
// ============================================================================

#define NODE_ID "led"

const int PWM_PIN  = 25;
const int PWM_FREQ = 5000;   // 5 kHz: above visible flicker, fine for the MOSFET
const int PWM_BITS = 8;      // duty 0..255

int brightness = 0;          // what we're showing now
int lastOnLevel = 255;       // what "ON" / "TOGGLE" goes back to

void applyBrightness(int b) {
  brightness = constrain(b, 0, 255);
  if (brightness > 0) lastOnLevel = brightness;
  ledcWrite(PWM_PIN, brightness);
  publishState(String(brightness));
}

void nodeSetup() {
  ledcAttach(PWM_PIN, PWM_FREQ, PWM_BITS);
  ledcWrite(PWM_PIN, 0);
}

void nodeHandleCommand(const String& cmd) {
  if (cmd == "ON")          applyBrightness(lastOnLevel);
  else if (cmd == "OFF")    applyBrightness(0);
  else if (cmd == "TOGGLE") applyBrightness(brightness ? 0 : lastOnLevel);
  else if (cmd.length() && isDigit(cmd[0])) applyBrightness(cmd.toInt());
  else Serial.printf("Unknown command: %s\n", cmd.c_str());
}

void nodeLoop() {}

// V1 stretch: perceived brightness isn't linear. Swap ledcWrite's argument for
// a gamma-corrected value: (int)(pow(brightness / 255.0, 2.2) * 255 + 0.5)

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
