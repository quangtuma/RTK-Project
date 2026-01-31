// Generic board

#include <RF24.h>
#include <SPI.h>
#include <nRF24L01.h>
#include <ArduinoJson.h>
#include "uart_dma.h"

// #define RF_CE PB2
// #define RF_CSN PB10
#define RF_CE PA12
#define RF_CSN PA11

#define LED_BUILTIN PA1

#define DEBUG

HardwareSerial SerialLog(PA10, PA9);

// SPIClass spi2(PB15, PB14, PB13);  // MOSI, MISO, SCK
SPIClass spi2(PB15, PB14, PB10);  // MOSI, MISO, SCK
RF24 radio(RF_CE, RF_CSN);

#define ROVER_ID 1  // MỖI ROVER SET KHÁC NHAU

#define RF_TYPE_RTCM 0xA1

struct RF_RTCM_Chunk {
  uint8_t type;      // 0xA1
  uint8_t batch_id;  // tăng mỗi 2s
  uint8_t seq;
  uint8_t total;
  uint8_t data[26];
};

#define RF_TYPE_ROVER 0xB1

RF_Rover_Report current_report = { 0xB1, 1, ROVER_ID, 0, 0, 0, 100, 0 };

const uint64_t ADDR_BASE_TO_ALL = 0xAABBCCDD11LL;
const uint64_t ADDR_ROVER_TO_BASE = 0xAABBCCDD21LL;  // theo rover ID

// buffer gom RTCM
uint8_t rtcm_buf[2048];
uint16_t rtcm_pos = 0;
uint8_t expect_total = 0;
uint8_t last_batch = 0;
bool rtcm_ready = false;
bool is_sent = true;

unsigned long report_timer = 0;
bool report_scheduled = false;
uint8_t pending_batch = 0;

static uint32_t last_rtcm_rx_ms = 0;
static uint32_t last_report_ms = 0;

// Cấu hình thời gian phản hồi (ms)
const unsigned long RESPONSE_DELAY = 50 + (ROVER_ID * 20);

void rf_init() {
  radio.begin(&spi2);
  radio.setDataRate(RF24_2MBPS);
  radio.setPALevel(RF24_PA_MIN);
  radio.setChannel(124);
  // radio.setAutoAck(false); // Tắt toàn bộ cơ chế Ack tự động  
  // radio.setCRCLength(RF24_CRC_16); // Dùng CRC 16-bit thay vì 8-bit để tránh nhận dữ liệu sai

  // radio.setRetries(15, 15);
  // radio.setAutoAck(true);

  radio.openReadingPipe(1, ADDR_BASE_TO_ALL);
  radio.openWritingPipe(ADDR_ROVER_TO_BASE);

  if (!radio.available()) {
    SerialLog.println("Don't connect to RX...!!");
    SerialLog.println("Waiting.......");
  }

  radio.startListening();
}

// uint16_t packets_received = 0;
// void handle_rtcm(RF_RTCM_Chunk &pkt) {

//   packets_received++;
//   if (pkt.seq == pkt.total - 1) { // Gói cuối cùng của batch
//       SerialLog.print("Batch ID: "); SerialLog.print(pkt.batch_id);
//       SerialLog.print(" Received: "); SerialLog.print(packets_received);
//       SerialLog.print("/"); SerialLog.println(pkt.total);
//       packets_received = 0;
//   }

//   // Thay đổi quan trọng: Reset trạng thái ngay khi có batch_id mới
//   if (pkt.batch_id != last_batch) {
//     rtcm_pos = 0;
//     expect_total = pkt.total;
//     last_batch = pkt.batch_id;
//     is_sent = false;      // Cho phép gửi report mới cho batch này
//     rtcm_ready = false;   // Reset trạng thái gom hàng
//     memset(rtcm_buf, 0, sizeof(rtcm_buf)); 
//   }

//   // Gom dữ liệu (nên kiểm tra giới hạn mảng)
//    if (pkt.seq < pkt.total && rtcm_pos < pkt.total) {
//     memcpy(&rtcm_buf[pkt.seq * 26], pkt.data, 26);
//     rtcm_pos++;
//   }

//   if (rtcm_pos >= expect_total && expect_total > 0) {
//     rtcm_ready = true;
//   }
// }

void handle_rtcm(RF_RTCM_Chunk &pkt) {
    // 1. Kiểm tra để tránh nhận trùng mảnh trong cùng một Batch (vẫn cần thiết khi tắt Ack)
    static uint8_t last_batch_id = 0xFF;
    static uint8_t last_seq_id = 0xFF;

    if (pkt.batch_id == last_batch_id && pkt.seq == last_seq_id) {
        return; // Bỏ qua nếu nhận trùng mảnh cũ do nhiễu hoặc Base gửi lặp
    }
    
    last_batch_id = pkt.batch_id;
    last_seq_id = pkt.seq;

    // 2. Gửi ngay lập tức dữ liệu 26 byte lên LC29 qua UART DMA
    // Hàm UART_Write của bạn đã có cơ chế Abort nên sẽ không bị treo
    //SerialLog.write(pkt.data, 26);
    UART_Write(pkt.data, 26); 
    
    digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN)); // Nháy led khi gửi report

    // 3. Vẫn cập nhật last_rtcm_rx_ms để phục vụ logic Response Delay
    last_rtcm_rx_ms = millis();
}

void setup() {
  SerialLog.begin(115200);
  rf_init();
  UART_DMA_Init();
  pinMode(LED_BUILTIN, OUTPUT);
}

void loop() {

  // Cập nhật dữ liệu mới nhất từ UART trước khi gửi
  process_gps_data();

  // --- BƯỚC 1: NHẬN DỮ LIỆU RF (LUÔN ƯU TIÊN) ---
  if (radio.available()) {
    RF_RTCM_Chunk pkt;
    radio.read(&pkt, sizeof(pkt));
    if (pkt.type == 0xA1) {
      handle_rtcm(pkt);
    }
  }

  // --- BƯỚC 2: GỬI DỮ LIỆU RTCM QUA UART DMA ---
  // if (rtcm_ready && !is_sent) {
  //   uint16_t actual_size = expect_total * 26;
  //   if (UART_Write(rtcm_buf, actual_size) == HAL_OK) {
  //     report_scheduled = true;
  //     report_timer = millis();
  //     pending_batch = last_batch;
      
  //     is_sent = true;    // Đánh dấu đã xử lý batch này
  //     rtcm_ready = false; 
  //   }
  // }

  // // 3. Gửi Report về Base (Non-blocking)
  // if (report_scheduled) {
  //   if (millis() - report_timer >= RESPONSE_DELAY) {
  //     send_rover_report();
  //     report_scheduled = false; 
  //     digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN)); // Nháy led khi gửi report
  //   }
  // }

  // if (rtcm_ready) {
  //   digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN)); // Nháy led khi gửi report
  //   UART_Write(rtcm_buf, expect_total * 26);
  //   rtcm_ready = false; 
  // }

  // --- GỬI REPORT VỀ BASE ĐÚNG CHU KỲ 1 GIÂY (Không đợi RTCM) ---
  if (millis() - last_report_ms >= 1000 && millis() - last_rtcm_rx_ms > 50) { 
    last_report_ms = millis();
    send_rover_report();
  }
}

void send_rover_report() {
  radio.stopListening();
  
  // Dọn dẹp bộ đệm phát trước khi gửi
  radio.flush_tx(); 

  // Gửi với tham số thứ 3 là '1' để tắt Auto-Ack (Gửi mù)
  // Việc này giúp tránh Rover bị treo 3-5s nếu Base không phản hồi kịp
  bool success = radio.write(&current_report, sizeof(current_report), 1);

#ifdef DEBUG
  if (success) SerialLog.println("Report OK");
  else SerialLog.println("Report Fail");
#endif

  radio.startListening();
}

void send_rover_report_safe() {
    // Kiểm tra xem kênh có đang bận (Carrier Detect) không
    // testCarrier() trả về true nếu có tín hiệu RF mạnh trên kênh (có thể là Base đang phát RTCM)
    if (radio.testCarrier()) {
        // Nếu kênh bận, trì hoãn một khoảng ngẫu nhiên (Random Backoff)
        delay(random(10, 50)); 
        return; // Thoát ra để vòng loop sau thử lại
    }
    
    // Nếu kênh rảnh, thực hiện gửi No-Ack
    send_rover_report();
}

void process_gps_data() {
  static uint8_t temp_buffer[UART_RX_BUFFER_SIZE];  // Buffer tạm để lấy dữ liệu từ DMA
  static char line_buffer[128];
  static int idx = 0;

  // 1. Đọc một lần tất cả dữ liệu mới từ DMA
  uint16_t received_len = UART_Read(temp_buffer, sizeof(temp_buffer));

  if (received_len > 0) {
#ifdef DEBUG
    SerialLog.print("NMEA Length: ");
    SerialLog.println(received_len);  // Xem có bao nhiêu byte
#endif
    // 2. Duyệt qua mảng vừa nhận được để tìm dòng GGA
    for (uint16_t i = 0; i < received_len; i++) {
      char c = (char)temp_buffer[i];

      if (c == '\n' || c == '\r') {
        if (idx > 10) {
          line_buffer[idx] = '\0';
          parse_gga(line_buffer);
        }
        idx = 0;
      } else if (idx < sizeof(line_buffer) - 1) {
        line_buffer[idx++] = c;
      }
    }
  }
}

void parse_gga(char *nmeastr) {

#ifdef DEBUG
  SerialLog.print("NMEA Recv: ");
  SerialLog.println(nmeastr);
#endif

  // Chỉ xử lý các câu tin GGA (chuẩn RTK)
  if (strstr(nmeastr, "GGA") == NULL) return;

  int field = 0;
  char *p = nmeastr;
  char *token;

  // Sử dụng strsep để xử lý các trường trống (,,) trong NMEA
  while ((token = strsep(&p, ",")) != NULL) {
    if (field == 1 && strlen(token) > 0) {  // Thời gian
      current_report.time = atol(token);
    } else if (field == 2 && strlen(token) > 0) {  // Vĩ độ
      float raw_lat = atof(token);
      int degrees = (int)(raw_lat / 100);
      float minutes = raw_lat - (degrees * 100);
      current_report.lat = (degrees + (minutes / 60.0)) * 1e7;
    } else if (field == 4 && strlen(token) > 0) {  // Kinh độ
      float raw_lon = atof(token);
      int degrees = (int)(raw_lon / 100);
      float minutes = raw_lon - (degrees * 100);
      current_report.lon = (degrees + (minutes / 60.0)) * 1e7;
    } else if (field == 6 && strlen(token) > 0) {  // Chế độ RTK
      current_report.modeRTK = atoi(token);
#ifdef DEBUG
      SerialLog.print("Mode detected: ");
      SerialLog.println(current_report.modeRTK);
#endif
    }
    field++;
  }
}
