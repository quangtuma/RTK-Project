#include "configs.h"
#include "uart_dma.h"
#include "rtcm_parser.h"
#include <ArduinoJson.h>

HardwareSerial SerialLog(PA10, PA9);

SPIClass RF_SPI(RF_SPI_MOSI, RF_SPI_MISO, RF_SPI_SCK); // MOSI, MISO, SCK
RF24 radio(RF_CE, RF_CSN);

uint8_t batch_id = 0;
uint32_t lastCycle = 0;
uint32_t lastTime = 0;

// mock RTCM buffer
uint8_t rtcm_data[UART_RX_BUFFER_SIZE];
uint16_t rtcm_length = 0;
uint8_t rtcm_count = 0;
uint32_t last_rtcm_rx_ms = 0;
bool cycle_done = false;
uint8_t buff_data[1024];

// design for multi rover
// uint8_t last_batch_from_rover[5] = {};

// ====== NETWORK CONFIG ======
byte mac[] = { 0xDE, 0xAD, 0xBE, 0xEF, 0xFE, 0xED };
IPAddress ip(192, 168, 1, 141);
IPAddress dnss(192, 168, 1, 1);
IPAddress gateway(192, 168, 1, 1);
IPAddress subnet(255, 255, 255, 0);

// ====== SERVER CONFIG ======
IPAddress server(192, 168, 1, 97);   // IP máy chạy simple_api_server.py
const uint16_t serverPort = 8001;
const char* hostHeader = "192.168.1.97";   // hoặc hostname

EthernetUDP Udp;
StaticJsonDocument<200> jsonData;
char udp_payload_buf[UDP_PAYLOAD_BUFF_SIZE];

void RF_Init() {
  radio.begin(&RF_SPI);
  radio.setDataRate(RF24_250KBPS);
  radio.setPALevel(RF24_PA_MAX);
  radio.setChannel(125);
  //radio.setRetries(15, 15);
  radio.setAutoAck(false);
  // radio.setCRCLength(RF24_CRC_16); // Dùng CRC 16-bit thay vì 8-bit để tránh nhận dữ liệu sai

  radio.openWritingPipe(ADDR_BASE_TO_ALL);

  for (int i = 0; i < 4; i++) {
    radio.openReadingPipe(i + 1, ADDR_ROVER_TO_BASE[i]);
  }

  if (!radio.available())
  {
    SerialLog.println("Don't connect to RX...!!");
    SerialLog.println("Waiting.......");
  }

  radio.startListening();
}

void send_rtcm_batch() {
  radio.stopListening();
  uint8_t total = (rtcm_length + RF_RTCM_CHUNK_DATA_SIZE - 1) / RF_RTCM_CHUNK_DATA_SIZE;

  for (uint8_t i = 0; i < total; i++) {
    RF_RTCM_Chunk pkt;
    pkt.type = RF_TYPE_RTCM;
    pkt.batch_id = batch_id;
    pkt.seq = i;
    pkt.total = total;

    memset(pkt.data, 0, RF_RTCM_CHUNK_DATA_SIZE);
    memcpy(pkt.data, &rtcm_data[i * RF_RTCM_CHUNK_DATA_SIZE], min(RF_RTCM_CHUNK_DATA_SIZE, rtcm_length - i * RF_RTCM_CHUNK_DATA_SIZE));

    if(!radio.write(&pkt, sizeof(pkt))){
      radio.flush_tx();
    }
    delay(2);  // tránh nghẽn RF
  }

  radio.startListening();
}

void setup() {
  SerialLog.begin(115200);
  pinMode(LED_BUILTIN, OUTPUT);

  LAN_Init();
  RF_Init();
  UART_DMA_Init();
  SerialLog.println("Inited!");
  delay(100);

#ifdef CONFIG_RTK
  config_status_survey();
#endif

}

bool config_status_survey()
{
  if (!config_rtk(STATUS_OF_THE_SURVEY_IN_CMD, sizeof(STATUS_OF_THE_SURVEY_IN_CMD)))
    return false;

  delay(50);

  if (!config_rtk(SAVE_CMD, sizeof(SAVE_CMD)))
    return false;

  return true;
}

bool config_rtk(const char *cmd, uint16_t size)
{
  bool result = false;
  char response[100];
  UART_Write((uint8_t*)cmd, size);
  UART_Read((uint8_t*)response, sizeof(response));

  if (strstr(response, RTK_RESPONSE_OK)) {
    result = true;
  }

  return result;
}

uint16_t time_send = 0;
void loop() {
  
  uint16_t n = UART_Read(buff_data, sizeof(buff_data));
  
  if (n > 0) {
    RTCM_Process(buff_data, n);
    last_rtcm_rx_ms = millis();
    cycle_done = false;
  }

  uint16_t pkg_len = 0;
  while (RTCM_GetPacket(buff_data, &pkg_len)) {
    memcpy(rtcm_data + rtcm_length, buff_data, pkg_len);
    rtcm_length += pkg_len;
    rtcm_count++;
  }

  if (!cycle_done &&
      rtcm_count > 0 &&
      millis() - last_rtcm_rx_ms > RTCM_IDLE_GAP_MS)
  {
    cycle_done = true;

#ifdef DEBUG
    SerialLog.print("RTCM cycle done, packets=");
    SerialLog.print(rtcm_count);
    SerialLog.print(", length=");
    SerialLog.println(rtcm_length);
#endif
    batch_id++;
    
    lastTime = micros();
    send_rtcm_batch();
    time_send = micros() - lastTime;
// SerialLog.print("Time(micros): ");
// SerialLog.println();
    rtcm_count = 0;
    rtcm_length = 0;
  }
  
  while (radio.available()) {
    RF_Rover_Report rpt;
    radio.read(&rpt, sizeof(rpt));

    if (rpt.rover_id == 1)
      digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));

    // onRoverReport(rpt);
  }
}

void onRoverReport(RF_Rover_Report &rpt) {
  // Tạo JSON và gửi ngay lập tức, không đợi phản hồi
  jsonData.clear();
  jsonData["rover_id"] = rpt.rover_id;
  jsonData["time"] = rpt.time;
  jsonData["lon"] = rpt.lon / 1e7;
  jsonData["lat"] = rpt.lat / 1e7;
  jsonData["battery"] = rpt.battery;
  jsonData["modeRTK"] = rpt.modeRTK;
  jsonData["timeS"] = time_send;
  
  serializeJson(jsonData, udp_payload_buf);
  
#ifdef DEBUG
  SerialLog.print("payload: ");
  SerialLog.println(udp_payload_buf);
#endif
  // Gửi qua UDP (Cực nhanh, không chặn luồng)
  Udp.beginPacket(server, serverPort);
  Udp.write(udp_payload_buf);
  Udp.endPacket();
}

void LAN_Init() {
  pinMode(W5500_RST, OUTPUT);
  digitalWrite(W5500_RST, LOW); delay(50);
  digitalWrite(W5500_RST, HIGH); delay(50);

  Ethernet.init(W5500_CS);
  Ethernet.begin(mac, ip); // Dùng IP tĩnh cho nhanh
  
  Udp.begin(8888); // Mở một cổng local bất kỳ
  SerialLog.print("UDP Ready, Local IP: ");
  SerialLog.println(Ethernet.localIP());
}

