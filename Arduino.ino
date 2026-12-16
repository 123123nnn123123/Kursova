const int PIR_PIN   = 2;
const int BTN_PIN   = 3;
const int RELAY_PIN = 7;
const int LDR_PIN   = A0;

const int RELAY_ON  = HIGH;   
const int RELAY_OFF = LOW;

int darkThreshold = 500;               
const unsigned long OFF_DELAY = 10000; // затримка вимкнення

enum Mode { AUTO, MANUAL_ON, MANUAL_OFF };
Mode mode = AUTO;

bool lightOn = false;
unsigned long lastMotion = 0;
unsigned long lastBtn = 0;
bool lastBtnState = HIGH;
unsigned long lastPrint = 0;

void setLight(bool on) {
  lightOn = on;
  digitalWrite(RELAY_PIN, on ? RELAY_ON : RELAY_OFF);
}

void setup() {
  pinMode(PIR_PIN, INPUT);
  pinMode(BTN_PIN, INPUT_PULLUP);
  pinMode(RELAY_PIN, OUTPUT);
  setLight(false);
  Serial.begin(9600);
  Serial.println("Система запущена. Режим: AUTO");
}

void loop() {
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

  // 2. Читання датчиків
  int light = analogRead(LDR_PIN);
  bool motion = digitalRead(PIR_PIN);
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
    } else if (lightOn && (now - lastMotion > OFF_DELAY)) {
      setLight(false);
    }
  }

  // 4. Вивід у Serial Monitor раз на секунду
  if (now - lastPrint > 1000) {
    lastPrint = now;
    Serial.print("Світло: "); Serial.print(light);
    Serial.print(" | Рух: ");  Serial.print(motion);
    Serial.print(" | Лампа: "); Serial.println(lightOn ? "ON" : "OFF");
  }
}
