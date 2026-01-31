#include "uart_dma.h"
#include "rtcm_parser.h"
#include "nrf.h"
#include "config.h"
#include <Ethernet2.h>
// #include <iostream>
// #include <queue>

SPIClass spi2(PB15, PB14, PB13); // MOSI, MISO, SCK
RF24 radio(PB2, PB10); // CE, CSN

uint8_t rx_data[RTCM_BUFFER_SIZE];
uint8_t rtcm_packet[RTCM_BUFFER_SIZE];
uint16_t rtcm_len = 0;
volatile uint8_t rtcm_count = 0;
volatile uint8_t is_send = 0;

uint8_t longlat_packet[RF_CHUNK_SIZE];
uint16_t longlat_packet_size = 0;

//std::queue<RtcmPacket> full_rtcm;
#define MAX_RTCM 6
RtcmPacket full_rtcm[MAX_RTCM];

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
const unsigned long intervalMs = 6000;
uint16_t res_count = 0;
bool current_status = 0;

StaticJsonDocument<200> data;

void setup() {
  Serial.begin(115200);  
  pinMode(LED_BUILTIN, OUTPUT);

  //LAN_Init();
  UART_DMA_Init();
  NRF_Init(&radio, BASE_ADDR, ROVER_ADDR, &spi2);
  Serial.println("RTCM DMA + nRF24 Advanced ready");

  delay(500);
 
  //LAN_Send_Json(creatInitJsonString());
}

void loop() {
  uint16_t n = UART_Read(rx_data, sizeof(rx_data));

  if (n > 0) {
    RTCM_Process(rx_data, n);

    while (RTCM_GetPacket(rtcm_packet, &rtcm_len)) {
#ifdef DEBUG
      Serial.print("RTCM packet len = ");
      Serial.println(rtcm_len);
#endif

      RtcmPacket packet;
      memcpy(packet.data, rtcm_packet, rtcm_len);
      packet.len = rtcm_len;

      full_rtcm[rtcm_count++] = packet;

      if (rtcm_count == MAX_RTCM)
      {      
        digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));
        is_send++;
        rtcm_count = 0;
      }
    }
  }

  // if (rtcm_count == MAX_RTCM)
  // {      
  //   digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));
    
  //   NRF_SwitchMode(TX_MODE);
  //   for (int i = 0; i < MAX_RTCM; i++)
  //     if (!NRF_Send(&full_rtcm[i])) {}
  //   is_send++;
  //   rtcm_count = 0;
  //   //processReceiving();
  // }

  if (is_send == 2) {
    NRF_SwitchMode((uint8_t)TX_MODE);
    for (int i = 0; i < MAX_RTCM; i++)
      if (!NRF_Send(&full_rtcm[i])) {}
    is_send = 0;
  }

  //processReceiving();

  NRF_Receive(longlat_packet, &longlat_packet_size);

  if (longlat_packet_size > 0)
  {
    digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));
    Serial.print("Long & lat: ");
    Serial.println((char*)longlat_packet);

    // String res = creatDataJsonString(12, 16.555, 108.123, 4);
    // LAN_Send_Json(res);
    
    memset(&longlat_packet, 0, longlat_packet_size);
    longlat_packet_size = 0;
    current_status = 1;
  }
}

void processReceiving()
{
  NRF_Receive(longlat_packet, &longlat_packet_size);

    if (longlat_packet_size > 0)
    {
      digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));
      Serial.print("Long & lat: ");
      Serial.println((char*)longlat_packet);

      // String res = creatDataJsonString(12, 16.555, 108.123, 4);
      // LAN_Send_Json(res);
      
      memset(&longlat_packet, 0, longlat_packet_size);
      longlat_packet_size = 0;
      current_status = 1;
    }
    else
    {
      if (millis() - lastSend >= intervalMs) {
        lastSend = millis();
        if (current_status != 1)
        {
          // String not_res = "Disconnect!";
          // LAN_Send_Json(not_res);
        }
        else
          current_status = 0;
      }
    }
}

void LAN_Init()
{
  pinMode(W5500_RST, OUTPUT);
  digitalWrite(W5500_RST, LOW);
  delay(10);
  digitalWrite(W5500_RST, HIGH);
  delay(10);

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


void LAN_Send_Json(String temp) {
  String payload = temp;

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
void LAN_Send_Echo(String temp) {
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

String creatDataJsonString(uint16_t id, float long_x, float lat_y, uint8_t mode)
{
  String dataStr;
  data["id"] = id;
  data["long"] = long_x;
  data["lat"] = lat_y;
  data["mode"] = mode; 
  serializeJson(data, dataStr);

  return dataStr;
}

String creatInitJsonString()
{
  String dataStr;
  data["init"] = "hello";
  serializeJson(data, dataStr);

  return dataStr;
}
