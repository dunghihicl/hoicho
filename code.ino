#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include <LittleFS.h>
#include <Preferences.h>

// Khai báo chân (Theo Saved Information của bạn)
const int CP_PINS[] = {4, 32, 33, 13, 27}; 
const int BUMP_PIN = 14; 

// Biến quản lý Game
Preferences pref;
bool isPlaying = false;
int countdownValue = 5;
float timeFactor = 1.0; // Hệ số ăn gian (1.0 là bình thường, >1.0 là kéo dài giây)
int currentCheckpoint = 0;

// Biến quản lý Tài chính
long totalProfit = 0;
int totalSessions = 0;
int ticketPrice = 10000;
int rewards[] = {5000, 10000, 20000, 50000, 100000}; 

AsyncWebServer server(80);
AsyncWebSocket ws("/ws");

// Hàm xử lý khi thua (Va chạm)
void handleGameOver() {
    isPlaying = false;
    ws.textAll("STATE_FAIL");
    Serial.println("VA CHAM! Ket thuc luot choi.");
    // Ở đây sẽ thêm lệnh phát file fail.mp3
}

// Hàm xử lý khi thắng 1 mốc
void handleCheckpoint(int index) {
    if (index == currentCheckpoint) {
        currentCheckpoint++;
        String msg = "CP_REACHED:" + String(index) + ":" + String(rewards[index]);
        ws.textAll(msg);
        if (index == 4) { // Thắng mốc cuối
            isPlaying = false;
            totalProfit -= rewards[4];
            pref.putLong("profit", totalProfit);
            ws.textAll("STATE_WIN");
        }
    }
}

void onEvent(AsyncWebSocket *server, AsyncWebSocketClient *client, AwsEventType type, void *arg, uint8_t *data, size_t len) {
    if (type == WS_EVT_DATA) {
        String msg = "";
        for (size_t i = 0; i < len; i++) msg += (char)data[i];
        
        if (msg == "START") {
            isPlaying = true;
            currentCheckpoint = 0;
            totalSessions++;
            totalProfit += ticketPrice;
            pref.putInt("sessions", totalSessions);
            pref.putLong("profit", totalProfit);
            ws.textAll("STATE_PLAYING");
        }
    }
}

void setup() {
    Serial.begin(115200);
    LittleFS.begin();
    pref.begin("tet_game", false);
    
    totalSessions = pref.getInt("sessions", 0);
    totalProfit = pref.getLong("profit", 0);

    for (int i : CP_PINS) pinMode(i, INPUT_PULLUP);
    pinMode(BUMP_PIN, INPUT_PULLUP);

    WiFi.softAPConfig(IPAddress(192, 168, 1, 1), IPAddress(192, 168, 1, 1), IPAddress(255, 255, 255, 0));
    WiFi.softAP("Hoi-Cho-Tet-2026", "88888888");

    ws.onEvent(onEvent);
    server.addHandler(&ws);

    // Đường dẫn view và admin
    server.on("/view", HTTP_GET, [](AsyncWebServerRequest *request){
        request->send(LittleFS, "/view.html", "text/html");
    });

    server.on("/admin", HTTP_GET, [](AsyncWebServerRequest *request){
        request->send(LittleFS, "/admin.html", "text/html");
    });

    // API lấy dữ liệu cho Admin
    server.on("/getStats", HTTP_GET, [](AsyncWebServerRequest *request){
        String json = "{\"profit\":" + String(totalProfit) + ",\"sessions\":" + String(totalSessions) + "}";
        request->send(200, "application/json", json);
    });

    server.begin();
}

void loop() {
    ws.cleanupClients();
    
    if (isPlaying) {
        // Kiểm tra va chạm
        if (digitalRead(BUMP_PIN) == LOW) {
            handleGameOver();
        }
        
        // Kiểm tra Checkpoints
        for (int i = 0; i < 5; i++) {
            if (digitalRead(CP_PINS[i]) == LOW) {
                handleCheckpoint(i);
            }
        }
    }
}