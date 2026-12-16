// Система автоматичного керування освітленням 
#include <WiFi.h>
#include <PubSubClient.h>

const int PIR_PIN   = 27;
const int BTN_PIN   = 26;
const int RELAY_PIN = 25;
const int LDR_PIN   = 34;

const int RELAY_ON  = HIGH;
const int RELAY_OFF = LOW;

// ---------- MQTT ----------
const char* MQTT_HOST = "broker.hivemq.com";
const int   MQTT_PORT = 1883;
const char* BASE      = "Sydorenko_esp";   

String tStatus, tAck, tCmd;

WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);

// ---------- Параметри системи ----------
int darkThreshold = 2000;          // АЦП 0-4095
unsigned long offDelay = 10000;    // мс

enum Mode { AUTO, MANUAL_ON, MANUAL_OFF };
Mode mode = AUTO;

bool lightOn = false;
unsigned long lastMotion = 0;
unsigned long lastBtn = 0;
bool lastBtnState = HIGH;
unsigned long lastPrint = 0;
unsigned long lastStatus = 0;
unsigned long lastReconnect = 0;
int lastLight = 0;
bool lastMotionState = false;

void setLight(bool on) {
  lightOn = on;
  digitalWrite(RELAY_PIN, on ? RELAY_ON : RELAY_OFF);
}

const char* modeName() {
  return (mode == AUTO) ? "AUTO" : (mode == MANUAL_ON) ? "ON" : "OFF";
}

void publishStatus() {
  char buf[200];
  snprintf(buf, sizeof(buf),
           "{\"light\":%d,\"motion\":%d,\"lamp\":%d,\"mode\":\"%s\",\"threshold\":%d,\"delay\":%lu}",
           lastLight, lastMotionState ? 1 : 0, lightOn ? 1 : 0, modeName(),
           darkThreshold, offDelay / 1000);
  mqtt.publish(tStatus.c_str(), buf);
}

void ack(const String& text) {
  mqtt.publish(tAck.c_str(), text.c_str());
  Serial.print("ACK: "); Serial.println(text);
}

// ---------- Обробка команд ----------
void onMessage(char* topic, byte* payload, unsigned int len) {
  String t = topic;
  String msg;
  for (unsigned int i = 0; i < len; i++) msg += (char)payload[i];
  msg.trim();
  Serial.print("MQTT <- "); Serial.print(t); Serial.print(" = "); Serial.println(msg);

  if (t == String(BASE) + "/cmd/mode") {
    if (msg == "auto") mode = AUTO;
    else if (msg == "on") mode = MANUAL_ON;
    else if (msg == "off") mode = MANUAL_OFF;
    else { ack("error: bad mode"); return; }
    ack("ok");
  } else if (t == String(BASE) + "/cmd/threshold") {
    int v = msg.toInt();
    if (v < 0 || v > 4095) { ack("error: threshold out of range"); return; }
    darkThreshold = v;
    ack("ok");
  } else if (t == String(BASE) + "/cmd/delay") {
    long s = msg.toInt();
    if (s < 0 || s > 600) { ack("error: delay out of range"); return; }
    offDelay = (unsigned long)s * 1000;
    ack("ok");
  } else {
    ack("error: unknown topic");
    return;
  }
  publishStatus();
}

// ---------- Підключення до брокера ----------
void mqttReconnect() {
  if (mqtt.connected()) return;
  if (millis() - lastReconnect < 3000) return;
  lastReconnect = millis();

  String id = "esp32-light-" + String((uint32_t)esp_random(), HEX);
  Serial.print("Підключення до MQTT... ");
  if (mqtt.connect(id.c_str())) {
    Serial.println("ok");
    mqtt.subscribe(tCmd.c_str());
    publishStatus();
  } else {
    Serial.print("помилка, код "); Serial.println(mqtt.state());
  }
}

void setup() {
  pinMode(PIR_PIN, INPUT);
  pinMode(BTN_PIN, INPUT_PULLUP);
  pinMode(RELAY_PIN, OUTPUT);
  setLight(false);
  Serial.begin(115200);
  Serial.println("Система запущена (ESP32 + MQTT). Режим: AUTO");

  tStatus = String(BASE) + "/status";
  tAck    = String(BASE) + "/ack";
  tCmd    = String(BASE) + "/cmd/#";

  WiFi.begin("Wokwi-GUEST", "", 6);
  Serial.print("Підключення до Wi-Fi");
  while (WiFi.status() != WL_CONNECTED) { delay(200); Serial.print("."); }
  Serial.println();
  Serial.print("IP: "); Serial.println(WiFi.localIP());

  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setCallback(onMessage);
}

void loop() {
  mqttReconnect();
  mqtt.loop();
  unsigned long now = millis();

  // 1. Кнопка
  bool btn = digitalRead(BTN_PIN);
  if (btn == LOW && lastBtnState == HIGH && now - lastBtn > 200) {
    lastBtn = now;
    mode = (Mode)((mode + 1) % 3);
    Serial.print("Режим: ");
    Serial.println(mode == AUTO ? "AUTO" : mode == MANUAL_ON ? "РУЧНИЙ ON" : "РУЧНИЙ OFF");
  }
  lastBtnState = btn;

  // 2. Датчики
  int light = analogRead(LDR_PIN);
  bool motion = digitalRead(PIR_PIN);
  lastLight = light;
  lastMotionState = motion;
  if (motion) lastMotion = now;

  // 3. Логіка керування
  if (mode == MANUAL_ON) {
    setLight(true);
  } else if (mode == MANUAL_OFF) {
    setLight(false);
  } else {
    bool isDark = (light > darkThreshold);
    if (motion && isDark) {
      setLight(true);
    } else if (lightOn && (now - lastMotion > offDelay)) {
      setLight(false);
    }
  }

  // 4. Публікація стану раз на 2 с
  if (mqtt.connected() && now - lastStatus > 2000) {
    lastStatus = now;
    publishStatus();
  }

  // 5. Вивід у Serial раз на секунду
  if (now - lastPrint > 1000) {
    lastPrint = now;
    Serial.print("t="); Serial.print(now / 1000.0, 2);
    Serial.print(" c | Світло: "); Serial.print(light);
    Serial.print(" | Рух: ");  Serial.print(motion);
    Serial.print(" | Лампа: "); Serial.println(lightOn ? "ON" : "OFF");
  }

  delay(10);
}
