#include <ArduinoJson.h>
#include <SoftwareSerial.h>

// --- CẤU HÌNH GIAO TIẾP ---
const byte rxPin = 10;
const byte txPin = 11;
SoftwareSerial espSerial(rxPin, txPin);

// --- CẤU HÌNH PHẦN CỨNG ---
#define MQ2_PIN A0
#define FLAME_PIN A1
#define RELAY_FAN 3
#define RELAY_PUMP 4
#define BUZZER_PIN 5

// --- CÁC BIẾN TOÀN CỤC ---
int gas_threshold = 185;
int flame_threshold = 700;

unsigned long previousLoopMillis = 0;
const long loopInterval = 1000;

bool sosActive = false;
unsigned long alarmStartTime = 0;
const long alarmLatchTime = 5000;
int sosState = 0;
unsigned long sosPreviousMillis = 0;
const int sosTimings[] = { 100, 100, 100, 100, 100, 300, 300, 100, 300, 100, 300, 300, 100, 100, 100, 100, 100, 700 };
const int sosNumStates = sizeof(sosTimings) / sizeof(int);

void setup() {
  Serial.begin(9600); // Cổng Serial gốc để gỡ lỗi trên máy tính
  espSerial.begin(9600); // Cổng Serial ảo để giao tiếp với ESP32

  pinMode(RELAY_FAN, OUTPUT);
  pinMode(RELAY_PUMP, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  digitalWrite(RELAY_FAN, HIGH);
  digitalWrite(RELAY_PUMP, HIGH);
  digitalWrite(BUZZER_PIN, LOW);
  
  Serial.println("Arduino Uno has started.");
}

void loop() {
  handleSensorsAndCommunication();
  handleBuzzer();
}

void handleSensorsAndCommunication() {
  if (millis() - previousLoopMillis >= loopInterval) {
    previousLoopMillis = millis();

    int gasValue = analogRead(MQ2_PIN);
    int flameValue = analogRead(FLAME_PIN);

    // Gửi log ra Serial Monitor để kiểm tra
    Serial.print("Sending -> Gas: "); Serial.print(gasValue);
    Serial.print(" | Flame: "); Serial.println(flameValue);

    StaticJsonDocument<128> txDoc;
    txDoc["gas"] = gasValue;
    txDoc["flame"] = flameValue;
    serializeJson(txDoc, espSerial);
    espSerial.println();

    if (espSerial.available() > 0) {
      String incomingData = espSerial.readStringUntil('\n');
      StaticJsonDocument<128> rxDoc;
      DeserializationError error = deserializeJson(rxDoc, incomingData);
      if (!error) {
        gas_threshold = rxDoc["gas_threshold"] | gas_threshold;
        flame_threshold = rxDoc["flame_threshold"] | flame_threshold;
        Serial.print("Thresholds updated -> Gas=");
        Serial.print(gas_threshold);
        Serial.print(", Flame=");
        Serial.println(flame_threshold);
      }
    }

    bool isFireDetected = (flameValue <= flame_threshold);
    bool isGasDetected = (gasValue > gas_threshold);
    bool isCurrentlyInAlarm = sosActive;

    if (isFireDetected || isGasDetected) {
      if (!isCurrentlyInAlarm) {
        Serial.println("!!! ALARM TRIGGERED !!!");
        alarmStartTime = millis();
        sosActive = true;
      }

      if (isFireDetected) {
        digitalWrite(RELAY_PUMP, LOW);
        digitalWrite(RELAY_FAN, LOW);
      } else {
        digitalWrite(RELAY_PUMP, HIGH);
        digitalWrite(RELAY_FAN, LOW);
      }
    } else {
      if (isCurrentlyInAlarm) {
        if (millis() - alarmStartTime >= alarmLatchTime) {
          Serial.println("--- ALARM OFF ---");
          digitalWrite(RELAY_PUMP, HIGH);
          digitalWrite(RELAY_FAN, HIGH);
          sosActive = false;
        }
      }
    }
  }
}

void handleBuzzer() {
  if (!sosActive) {
    digitalWrite(BUZZER_PIN, LOW);
    sosState = 0;
    return;
  }
  unsigned long currentMillis = millis();
  if (currentMillis - sosPreviousMillis >= sosTimings[sosState]) {
    sosPreviousMillis = currentMillis;
    sosState = (sosState + 1) % sosNumStates;
    digitalWrite(BUZZER_PIN, (sosState % 2 != 0));
  }
}