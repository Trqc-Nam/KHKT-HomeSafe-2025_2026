#include <ArduinoJson.h>
#include <SoftwareSerial.h>

// ==========================
// --- CẤU HÌNH GIAO TIẾP ---
// ==========================
const byte RX_PIN = 10;
const byte TX_PIN = 11;
SoftwareSerial espSerial(RX_PIN, TX_PIN); // Arduino RX, TX

// ==========================
// --- CẤU HÌNH PHẦN CỨNG ---
// ==========================
#define MQ2_PIN A0
#define FLAME_PIN A1
#define RELAY_FAN 4
#define RELAY_PUMP 3
#define BUZZER_PIN 5

// ==========================
// --- CÁC BIẾN TOÀN CỤC ---
// ==========================
int gas_threshold = 185;
int flame_threshold = 700;

unsigned long previousLoopMillis = 0;
const long loopInterval = 1000;

bool sosActive = false;
unsigned long alarmStartTime = 0;
const long alarmLatchTime = 5000;

// SOS pattern
int sosState = 0;
unsigned long sosPreviousMillis = 0;
const int sosTimings[] = { 100, 100, 100, 100, 100, 300, 300, 100, 300, 100, 300, 300, 100, 100, 100, 100, 100, 700 };
const int sosNumStates = sizeof(sosTimings) / sizeof(int);

// Bộ đệm nhận dữ liệu từ ESP (non-blocking)
String espBuffer = "";

// ==========================
// --- HÀM KHỞI ĐỘNG ---
// ==========================
void setup() {
  Serial.begin(9600);
  espSerial.begin(9600);

  pinMode(RELAY_FAN, OUTPUT);
  pinMode(RELAY_PUMP, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  digitalWrite(RELAY_FAN, HIGH);
  digitalWrite(RELAY_PUMP, HIGH);
  digitalWrite(BUZZER_PIN, LOW);

  Serial.println("Arduino UNO started successfully.");
}

// ==========================
// --- VÒNG LẶP CHÍNH ---
// ==========================
void loop() {
  handleESPCommunication();
  handleSensors();
  handleBuzzer();
}

// ==========================
// --- XỬ LÝ GIAO TIẾP ESP ---
// ==========================
void handleESPCommunication() {
  // Đọc từng ký tự non-blocking
  while (espSerial.available()) {
    char c = espSerial.read();
    if (c == '\n') {
      // Nhận được gói JSON hoàn chỉnh
      StaticJsonDocument<128> rxDoc;
      DeserializationError error = deserializeJson(rxDoc, espBuffer);
      if (!error) {
        gas_threshold = rxDoc["gas_threshold"] | gas_threshold;
        flame_threshold = rxDoc["flame_threshold"] | flame_threshold;
        Serial.print("Cập nhật ngưỡng -> Gas=");
        Serial.print(gas_threshold);
        Serial.print(", Flame=");
        Serial.println(flame_threshold);
      } else {
        Serial.print("Lỗi JSON: ");
        Serial.println(error.c_str());
      }
      espBuffer = ""; // Reset buffer
    } else {
      espBuffer += c;
      if (espBuffer.length() > 200) espBuffer = ""; // tránh tràn chuỗi
    }
  }
}

// ==========================
// --- XỬ LÝ CẢM BIẾN ---
// ==========================
void handleSensors() {
  if (millis() - previousLoopMillis >= loopInterval) {
    previousLoopMillis = millis();

    int gasValue = analogRead(MQ2_PIN);
    int flameValue = analogRead(FLAME_PIN);
    Serial.print("Gửi -> Gas: ");
    Serial.print(gasValue);
    Serial.print(" | Flame: ");
    Serial.println(flameValue);

    // Gửi JSON sang ESP32
    StaticJsonDocument<128> txDoc;
    txDoc["gas"] = gasValue;
    txDoc["flame"] = flameValue;
    serializeJson(txDoc, espSerial);
    espSerial.println();

    bool fireDetected = (flameValue <= flame_threshold);
    bool gasDetected = (gasValue > gas_threshold);

    if (fireDetected || gasDetected) {
      if (!sosActive) {
        sosActive = true;
        alarmStartTime = millis();
        Serial.println("PHÁT HIỆN NGUY HIỂM!");
      }

      // Điều khiển relay theo loại cảnh báo
      if (fireDetected) {
        digitalWrite(RELAY_PUMP, LOW);
        digitalWrite(RELAY_FAN, LOW);
      } else {
        digitalWrite(RELAY_PUMP, HIGH);
        digitalWrite(RELAY_FAN, LOW);
      }

    } else {
      // Khi hết cảnh báo
      if (sosActive && millis() - alarmStartTime >= alarmLatchTime) {
        sosActive = false;
        Serial.println("An toàn trở lại.");
        digitalWrite(RELAY_PUMP, HIGH);
        digitalWrite(RELAY_FAN, HIGH);
      }
    }
  }
}

// ==========================
// --- XỬ LÝ ÂM THANH BÁO ĐỘNG ---
// ==========================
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