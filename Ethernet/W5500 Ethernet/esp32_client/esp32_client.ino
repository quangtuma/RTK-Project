/*
   ESP32 + W5500
   ──────────────────────────────────────────────────────────
   - Mỗi 5 giây POST JSON {temperature:…} tới /data
   - Ngay sau đó gửi GET /echo?device=esp32&temp=… lên server
   - Đọc và in phản hồi lên Serial
*/

#include <SPI.h>
#include <Ethernet2.h>

// CS / RST cho W5500
#define W5500_CS PA4
#define W5500_RST PB0

// ====== NETWORK CONFIG ======
byte mac[] = { 0xDE, 0xAD, 0xBE, 0xEF, 0xFE, 0xED };
IPAddress ip(192, 168, 1, 141);
IPAddress dnss(192, 168, 1, 1);
IPAddress gateway(192, 168, 1, 1);
IPAddress subnet(255, 255, 255, 0);


// ====== SERVER CONFIG ======
IPAddress server(192, 168, 1, 97);   // IP máy chạy simple_api_server.py
const uint16_t serverPort = 8000;
const char* hostHeader = "192.168.1.97";   // hoặc hostname

// ====== OBJECTS ======
EthernetClient client;
unsigned long  lastSend  = 0;
const unsigned long intervalMs = 5000;

// ─────────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  delay(100);

  pinMode(W5500_RST, OUTPUT);
  digitalWrite(W5500_RST, LOW);
  delay(10);
  digitalWrite(W5500_RST, HIGH);
  delay(100);

  Serial.println("Initializing Ethernet (W5500)...");
  Ethernet.init(W5500_CS);
  if (Ethernet.begin(mac) == 0) {
    Serial.println("DHCP failed, fallback to static IP.");
    Ethernet.begin(mac, ip, dnss, gateway, subnet);
  }
  Serial.print("Local IP: ");
  Serial.println(Ethernet.localIP());
  delay(1000);
}

void loop() {
  unsigned long now = millis();
  if (now - lastSend >= intervalMs) {
    lastSend = now;

    // 1) Thu thập dữ liệu (demo random nhiệt độ)
    float temperature = random(200, 350) / 10.0;  // 20.0–35.0 ℃

    // 2) Gửi POST /data
    sendJsonPost(temperature);

    // 3) Gửi GET /echo
    sendEchoGet(temperature);
  }
}

// ──────────────────────────────────────────────────────────
// GỬI POST /data  -------------------------------------------------
void sendJsonPost(float temp) {
  String payload = String("{\"temperature\":") + temp + "}";

  Serial.println("\n[POST] Connecting…");
  if (!client.connect(server, serverPort)) {
    Serial.println("❌ POST connect failed");
    client.stop();
    return;
  }

  client.print(F("POST /data HTTP/1.1\r\n"));
  client.print(F("Host: "));  client.print(hostHeader); client.print(F("\r\n"));
  client.print(F("Content-Type: application/json\r\n"));
  client.print(F("Content-Length: ")); client.print(payload.length()); client.print(F("\r\n\r\n"));
  client.print(payload);

  readResponse();
  Serial.println("[POST] Done");
}

// GỬI GET /echo?device=esp32&temp=...  -----------------------------
void sendEchoGet(float temp) {
  // Tạo chuỗi query
  String url = String("/echo?device=esp32&temp=") + temp;

  Serial.println("\n[GET] Connecting…");
  if (!client.connect(server, serverPort)) {
    Serial.println("❌ GET connect failed");
    client.stop();
    return;
  }

  client.print(F("GET "));
  client.print(url);
  client.print(F(" HTTP/1.1\r\n"));
  client.print(F("Host: ")); client.print(hostHeader); client.print(F("\r\n"));
  client.print(F("Connection: close\r\n\r\n"));   // Không có body nên kết thúc header luôn

  readResponse();
  Serial.println("[GET] Done");
}

// ĐỌC PHẢN HỒI CHUNG  ----------------------------------------------
void readResponse() {
  unsigned long tStart = millis();
  while (client.connected() && millis() - tStart < 3000) {
    while (client.available()) {
      char c = client.read();
      Serial.write(c);
      tStart = millis();           // reset timeout khi còn data
    }
  }
  client.stop();
}
