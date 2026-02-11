// generic board

#include "uart_dma.h"

#define ROVER_ID 1 
#define TX_STORAGE_SIZE 2048 

RF_Rover_Report current_report = { RF_TYPE_ROVER, 1, ROVER_ID, 0, 0, 0, 100, 0 };

HardwareSerial SerialLog(PA10, PA9);

SPIClass RF_SPI(RF_SPI_MOSI, RF_SPI_MISO, RF_SPI_SCK); // MOSI, MISO, SCK
RF24 radio(RF_CE, RF_CSN);

unsigned long last_rf_rx_ms = 0;
unsigned long last_report_ms = 0;
volatile bool rf_data_event = false;
extern bool uart_idle_flag;

extern UART_HandleTypeDef* huart2;
static uint8_t tx_storage[TX_STORAGE_SIZE];
static uint16_t head = 0, tail = 0;
static uint8_t dma_active_buffer[2048]; // Buffer riêng cho DMA đang truyền

volatile uint16_t rx_message_count_in_s = 0;

void setup() {
  // put your setup code here, to run once:
  SerialLog.begin(115200);
  pinMode(LED_BUILTIN, OUTPUT);
  
  pinMode(RF_SPI_IRQ, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(RF_SPI_IRQ), check_rf_irq, FALLING);
  
  RF_Init();
  UART_DMA_Init();
  SerialLog.println("Inited!");
}

void loop() {
  // put your main code here, to run repeatedly:
  // if (radio.available()) {
  //   RF_RTCM_Chunk pkt;
  //   radio.read(&pkt, sizeof(pkt));
  //   if (pkt.type == 0xA1) {
  //     handle_rtcm(pkt);
  //   }
  //   last_rf_rx_ms = millis();
  // }
  check_cmd();

  process_rf_receive();

  process_gps_data();

  UART_DMA_Process_TX();

  if (millis() - last_report_ms >= 1000 && millis() - last_rf_rx_ms > 100) { 
    last_report_ms = millis();
    send_rover_report((uint8_t)RF_TYPE_ROVER);
#ifdef DEBUG_
    SerialLog.print("rtcm-packet-count=");
    SerialLog.println(rx_message_count_in_s);
    rx_message_count_in_s = 0;
#endif
  }
}

void RF_Init() {

  RF_SPI.begin(); 

  if (!radio.begin(&RF_SPI))
  {
    SerialLog.println("RF start fail..");
  }
  radio.setDataRate(RF24_2MBPS); // RF24_250KBPS, RF24_1MBPS, RF24_2MBPS
  radio.setPALevel(RF24_PA_HIGH);
  radio.setChannel(RF_CHANNEL);
  radio.setAutoAck(false);            // Chế độ Broadcast
  // radio.setRetries(0, 0);   

  radio.openReadingPipe(1, ADDR_BASE_TO_ALL);
  radio.openWritingPipe(ADDR_ROVER_TO_BASE[ROVER_ID - 1]);

  if (!radio.available())
  {
    SerialLog.println("Don't connect to RX...!!");
    SerialLog.println("Waiting.......");
  }

  radio.startListening();
}

void check_rf_irq()
{
  rf_data_event = true;
}

void process_rf_receive()
{
  if (rf_data_event) {
    rf_data_event = false; // Reset cờ phần mềm

    bool tx_ok, tx_fail, rx_ready;
    // LỆNH QUAN TRỌNG: Đọc trạng thái và xóa cờ ngắt trên chip RF
    // Giúp chân IRQ quay lại mức HIGH để có thể nhận ngắt lần sau
    radio.whatHappened(tx_ok, tx_fail, rx_ready);

    // 1. Nếu có dữ liệu đến (RX_DR)
    if (rx_ready) {
      uint8_t limit = 0;
      while (radio.available() && limit < 5) {
        RF_RTCM_Chunk pkt;
        radio.read(&pkt, sizeof(pkt));
        if (pkt.type == RF_TYPE_RTCM) {
          handle_rtcm(pkt);
          limit++;
        }
      }
    }

    // 2. Nếu gửi thất bại (MAX_RT) - Rất quan trọng để không treo IRQ
    if (tx_fail) {
        radio.flush_tx(); 
        // SerialLog.println("Gửi lỗi!");
    }

    // 3. Nếu gửi thành công (TX_DS)
    if (tx_ok) {
        // Có thể dùng để báo hiệu đã gửi xong batch RTCM
    }
  }
}

void check_cmd()
{
  if (SerialLog.available()) {
    char buf[10];
    int len = SerialLog.readBytesUntil('\n', buf, sizeof(buf) - 1);
    buf[len] = '\0';

    if (len > 0 && buf[len - 1] == '\r') buf[len - 1] = '\0';

    if (strcmp(buf, RF_RESPONSE_PRESS) == 0) {
        send_rover_report((uint8_t)RF_TYPE_PRESS);
    }
  }
}

void handle_rtcm(RF_RTCM_Chunk &pkt) {
  // 1. Kiểm tra để tránh nhận trùng mảnh trong cùng một Batch (vẫn cần thiết khi tắt Ack)
  static uint8_t last_batch_id = 0xFF;
  static uint8_t last_seq_id = 0xFF;

  if (pkt.batch_id == last_batch_id && pkt.seq == last_seq_id) {
      return; // Bỏ qua nếu nhận trùng mảnh cũ do nhiễu hoặc Base gửi lặp
  }

  last_batch_id = pkt.batch_id;
  last_seq_id = pkt.seq;

#ifdef DEBUG
  // SerialLog.print("batch_id=");
  // SerialLog.println(pkt.batch_id);
  // SerialLog.print("seq=");
  // SerialLog.println(pkt.seq);
#endif

  //SerialLog.write(pkt.data, 26);

  UART_Write_Queue(pkt.data, 26);
  rx_message_count_in_s++;
  // digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));

  // 3. Vẫn cập nhật last_rf_rx_ms để phục vụ logic Response Delay
  last_rf_rx_ms = millis();
}

void send_rover_report(uint8_t type) {
  radio.stopListening();

  RF_Rover_Report report;
  report = current_report;
  report.type = type == RF_TYPE_ROVER ? RF_TYPE_ROVER : RF_TYPE_PRESS;
  bool success = radio.write(&report, sizeof(report));

#ifdef DEBUG_
  SerialLog.print(type, HEX);
  if (success) 
  {
    SerialLog.println(", report ok");
  }
  else 
  {
    radio.flush_tx(); 
    SerialLog.println(", report fail");
  }
#endif

  radio.startListening();
}

void process_gps_data() {
  static uint8_t temp_buffer[UART_RX_BUFFER_SIZE];  // Buffer tạm để lấy dữ liệu từ DMA
  static char line_buffer[128];
  static int idx = 0;

  uint16_t received_len = 0;
  if (uart_idle_flag) {
    uart_idle_flag = false;
    
    // Đọc toàn bộ cụm dữ liệu IDLE vừa báo
    received_len = UART_Read(temp_buffer, sizeof(temp_buffer));
  }

  if (received_len > 0) {
#ifdef DEBUG
    SerialLog.print("NMEA=");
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
  float alt = 0, geoid = 0;
  uint8_t satUsed = 0;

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
    } else if (field == 7 && strlen(token) > 0) {  // Number of satellites in use
      satUsed = atoi(token);
    } else if (field == 9 && strlen(token) > 0) {  // Độ cao so với mặt nước biển (MSL)
      alt = atof(token); 
    } else if (field == 11 && strlen(token) > 0) { // Độ cao Geoid (Geoid Separation)
      geoid = atof(token);
    }
    field++;
  }

#ifdef DEBUG_
  SerialLog.print("Mode=");
  SerialLog.print(current_report.modeRTK);
  SerialLog.print(", lat=");
  SerialLog.print(current_report.lat);
  SerialLog.print(", long=");
  SerialLog.print(current_report.lon);
  SerialLog.print(", satUsed=");
  SerialLog.print(satUsed);
  SerialLog.print(", h=");
  SerialLog.println(alt + geoid);
#endif
  if (current_report.modeRTK == 4)
  {
    digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));
  }
}

// Hàm nạp dữ liệu từ RF24 vào hàng đợi
void UART_Write_Queue(uint8_t *pData, uint16_t Size) {
    for (uint16_t i = 0; i < Size; i++) {
        uint16_t next = (head + 1) % TX_STORAGE_SIZE;
        if (next != tail) { // Nếu chưa đầy thì nạp vào
            tx_storage[head] = pData[i];
            head = next;
        }
    }
}

void UART_DMA_Process_TX() {
    // 1. Kiểm tra xem Stream DMA có đang CHẠY không (bit EN)
    // Nếu EN = 0 nghĩa là DMA đã gửi xong và tự tắt
    if (!(DMA1_Stream6->CR & DMA_SxCR_EN)) {
        
        // 2. Xóa cờ hoàn thành (Transfer Complete) để chuẩn bị lượt mới
        DMA1->HIFCR = DMA_HIFCR_CTCIF6 | DMA_HIFCR_CHTIF6;

        // 3. Nếu hàng đợi có dữ liệu
        if (head != tail) {
            uint16_t count = 0;
            // Lấy tối đa 2048 byte hoặc đến khi hết dữ liệu trong hàng đợi
            while (head != tail && count < 2048) {
                dma_active_buffer[count++] = tx_storage[tail];
                tail = (tail + 1) % TX_STORAGE_SIZE;
            }

            if (count > 0) {
                // 4. Nạp cấu hình trực tiếp vào thanh ghi DMA
                DMA1_Stream6->M0AR = (uint32_t)dma_active_buffer; // Địa chỉ nguồn
                DMA1_Stream6->PAR  = (uint32_t)&USART2->DR;       // Đích là thanh ghi UART DR
                DMA1_Stream6->NDTR = count;                       // Số lượng byte
                
                // 5. Bật USART2 DMA Transmitter (nếu chưa bật)
                USART2->CR3 |= USART_CR3_DMAT;
                
                // 6. Kích hoạt DMA Stream 6
                DMA1_Stream6->CR |= DMA_SxCR_EN;

                // 7. Cập nhật trạng thái HAL để đánh lừa các hàm khác (nếu cần)
                huart2->gState = HAL_UART_STATE_READY;
            }
        }
    }
}
