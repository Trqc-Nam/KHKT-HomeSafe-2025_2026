// =================================================================
// Code nạp mạch ESP32 của sản phẩm KHKT Nhà An Toàn
// Thành viên: Trương Quốc Nam - 12A1
// GVHD: Phan Ánh Huy
// =================================================================

#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>

// =================================================================
// --- PHẦN CẤU HÌNH ---
// =================================================================
#define AP_SSID "HomeSafe_TPK_Control"
#define AP_PASSWORD "12345678"

// =================================================================
// --- CÁC BIẾN TOÀN CỤC ---
// =================================================================
WebServer server(80);
HardwareSerial SerialArduino(2);

int currentGas = 0;
int currentFlame = 999;
int flame_threshold = 700;
int gas_threshold = 185;
String currentStatus = "normal";

unsigned long lastArduinoRead = 0;
const long arduinoReadInterval = 1000;

// =================================================================
// --- KHAI BÁO CÁC HÀM ---
// =================================================================
void handleRoot();
void handleGetData();
void handleSetConfig();
void handleNotFound();

// =================================================================
// --- HÀM SETUP CHÍNH ---
// =================================================================
void setup() {
  Serial.begin(115200);
  SerialArduino.begin(9600, SERIAL_8N1, 16, 17);

  Serial.println("\nConfiguring access point...");
  WiFi.softAP(AP_SSID, AP_PASSWORD);
  IPAddress myIP = WiFi.softAPIP();
  Serial.print("AP IP address: ");
  Serial.println(myIP);

  server.on("/", HTTP_GET, handleRoot);
  server.on("/data", HTTP_GET, handleGetData);
  server.on("/config", HTTP_POST, handleSetConfig);
  server.onNotFound(handleNotFound);

  server.begin();
  Serial.println("HTTP server started.");
}

// =================================================================
// --- VÒNG LẶP LOOP CHÍNH ---
// =================================================================
void loop() {
  server.handleClient();

  if (millis() - lastArduinoRead >= arduinoReadInterval) {
    lastArduinoRead = millis();

    if (SerialArduino.available() > 0) {
      String dataFromArduino = SerialArduino.readStringUntil('\n');
      dataFromArduino.trim();
      
      if (dataFromArduino.length() > 0) {
        StaticJsonDocument<256> doc;
        if (deserializeJson(doc, dataFromArduino) == DeserializationError::Ok) {
            currentGas = doc["gas"];
            currentFlame = doc["flame"];
        }
      }
    }

    bool isFire = (currentFlame <= flame_threshold);
    bool isGas = (currentGas > gas_threshold);
    currentStatus = isFire ? "fire_alert" : (isGas ? "gas_alert" : "normal");
  }
}

// =================================================================
// --- CÁC HÀM XỬ LÝ WEB SERVER ---
// =================================================================
void handleRoot() {
  String html = R"RAW_HTML(
<!DOCTYPE html>
<html lang="vi"><head><meta charset="UTF-8"><meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>HomeSafe TPK Control</title>
<style>
    :root{--bg:#121212;--surface:#1e1e1e;--text:#e0e0e0;--primary:#983cfa;--primary-glow:rgba(187,134,252,0.5);--success:#03dac6;--danger:#cf6679;}
    body{font-family:system-ui,-apple-system,BlinkMacSystemFont,'Segoe UI',Roboto,Oxygen,Ubuntu,Cantarell,'Open Sans','Helvetica Neue',sans-serif;background-color:var(--bg);color:var(--text);padding:20px;display:flex;justify-content:center;}
    .container{width:100%;max-width:700px;}
    header{text-align:center;margin-bottom:30px;padding-bottom:20px;border-bottom:1px solid rgba(255,255,255,0.1);}
    h1{color:var(--primary);font-size:2.2rem;margin-bottom:5px;text-shadow:0 0 8px var(--primary-glow);}
    header p{color:#aaa;font-size:1rem;}
    .monitoring-grid{display:grid;grid-template-columns:1fr 1fr;gap:20px;margin-bottom:30px;}
    .card{background:var(--surface);border-radius:12px;padding:25px;border:1px solid rgba(255,255,255,0.1);transition:transform 0.3s,box-shadow 0.3s;}
    .card:hover{transform:translateY(-5px);box-shadow:0 8px 30px rgba(0,0,0,0.4);}
    .card-header{display:flex;align-items:center;margin-bottom:15px;}.card-icon{font-size:1.8rem;margin-right:15px;}
    .card-title{font-size:1.1rem;font-weight:600;color:#ccc;}.card-value{font-size:3rem;font-weight:700;text-align:center;margin:10px 0;}
    .gas-value{color:#80deea;}.flame-value{color:#ffab91;}
    .status-full{grid-column:1/-1;}.status-value{color:var(--success);transition:color 0.5s;}
    .alert-value{color:var(--danger);animation:glow-text 1.5s infinite alternate;}
    .settings-panel{background:var(--surface);border-radius:12px;padding:30px;border:1px solid rgba(255,255,255,0.1);}
    .settings-title{font-size:1.5rem;text-align:center;margin-bottom:25px;color:var(--primary);}
    .form-group{margin-bottom:20px;}label{display:block;margin-bottom:8px;color:#aaa;}
    input{width:100%;padding:12px;border:1px solid #333;border-radius:8px;background:#2d2d2d;color:var(--text);font-size:1rem;}
    input:focus{outline:none;border-color:var(--primary);box-shadow:0 0 0 3px rgba(187,134,252,0.3);}
    button{width:100%;padding:14px;background:var(--primary);color:#FFFFFF;border:none;border-radius:8px;font-size:1.1rem;font-weight:600;cursor:pointer;transition:background 0.3s;}
    button:hover{background:#fc2bac;}
    @keyframes glow-text{from{text-shadow:0 0 8px var(--danger);}to{text-shadow:0 0 16px var(--danger);}}
</style>
</head>
<body><div class="container">
<header><h1>HomeSafe TPK Control</h1><p>Hệ thống giám sát nội bộ</p></header>
<div class="monitoring-grid">
    <div class="card"><div class="card-header"><span class="card-icon">💨</span><h2 class="card-title">Khí Gas</h2></div><div class="card-value gas-value" id="gasValue">--</div></div>
    <div class="card"><div class="card-header"><span class="card-icon">🔥</span><h2 class="card-title">Lửa</h2></div><div class="card-value flame-value" id="flameValue">--</div></div>
    <div class="card status-full"><div class="card-header"><span class="card-icon">🛡️</span><h2 class="card-title">Trạng Thái</h2></div><div class="card-value status-value" id="statusText">...</div></div>
</div>
<div class="settings-panel">
    <h2 class="settings-title">Cài Đặt Ngưỡng</h2>
    <div class="form-group"><label for="gasThreshold">Ngưỡng Gas ( > )</label><input type="number" id="gasThreshold"></div>
    <div class="form-group"><label for="flameThreshold">Ngưỡng Lửa ( ≤ )</label><input type="number" id="flameThreshold"></div>
    <button onclick="saveConfig()">Lưu Cấu Hình</button>
</div>
<p>Hệ thống điều khiển mạch của sản phầm Nhà An Toàn - KHKT</p>
<p>Truong Quoc Nam Copyright</p>
</div>

<script>
let lastStatus="normal";function updateData(){fetch("/data").then(r=>r.json()).then(d=>{document.getElementById("gasValue").textContent=d.gas;document.getElementById("flameValue").textContent=d.flame;let s=document.getElementById("statusText");s.textContent=d.status.replace("_"," ").toUpperCase();if(d.status.includes("alert")){s.classList.remove("status-value");s.classList.add("alert-value")}else{s.classList.remove("alert-value");s.classList.add("status-value")}if(document.activeElement.id!=="gasThreshold")document.getElementById("gasThreshold").value=d.gas_threshold;if(document.activeElement.id!=="flameThreshold")document.getElementById("flameThreshold").value=d.flame_threshold;if(d.status.includes("alert")&&lastStatus==="normal"){triggerNotification(d)}lastStatus=d.status}).catch(e=>console.error("Error:",e))}
function triggerNotification(d){if("Notification"in window&&Notification.permission==="granted"){let t=d.status==="fire_alert"?"🔥 CẢNH BÁO CHÁY!":"💨 CẢNH BÁO KHÍ GAS!",o=`Phát hiện bất thường! Khí: ${d.gas}, Lửa: ${d.flame}`;new Notification(t,{body:o,vibrate:[200,100,200]})}}
function saveConfig(){let d=new URLSearchParams;d.append("gas",document.getElementById("gasThreshold").value);d.append("flame",document.getElementById("flameThreshold").value);fetch("/config",{method:"POST",headers:{"Content-Type":"application/x-www-form-urlencoded"},body:d}).then(r=>r.json()).then(d=>{d.status==="success"?(alert("✅ Lưu thành công!"),updateData()):alert("❌ Lỗi: "+d.message)}).catch(e=>console.error("Error:",e))}
document.addEventListener("DOMContentLoaded",()=>{if("Notification"in window&&Notification.permission!=="denied")Notification.requestPermission()});setInterval(updateData,2e3);window.onload=updateData;
</script>
</body></html>
)RAW_HTML";
  server.send(200, "text/html", html);
}


void handleGetData() {
  StaticJsonDocument<256> doc;
  doc["gas"] = currentGas; doc["flame"] = currentFlame; doc["status"] = currentStatus;
  doc["gas_threshold"] = gas_threshold; doc["flame_threshold"] = flame_threshold;
  String jsonResponse;
  serializeJson(doc, jsonResponse);
  server.send(200, "application/json", jsonResponse);
}

void handleSetConfig() {
  if (server.hasArg("gas") && server.hasArg("flame")) {
    gas_threshold = server.arg("gas").toInt();
    flame_threshold = server.arg("flame").toInt();
    Serial.printf("Web set new thresholds: Gas=%d, Flame=%d\n", gas_threshold, flame_threshold);
    
    StaticJsonDocument<128> txDoc;
    txDoc["gas_threshold"] = gas_threshold;
    txDoc["flame_threshold"] = flame_threshold;
    serializeJson(txDoc, SerialArduino);
    SerialArduino.println();
    
    server.send(200, "application/json", "{\"status\":\"success\"}");
  } else {
    server.send(400, "application/json", "{\"status\":\"error\",\"message\":\"Missing data\"}");
  }
}

void handleNotFound() { server.send(404, "text/plain", "404: Not Found"); }