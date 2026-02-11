// generic board

#include "rtcm_parser.h"
#include "uart_dma.h"

HardwareSerial SerialLog(PA10, PA9);

SPIClass RF_SPI(RF_SPI_MOSI, RF_SPI_MISO, RF_SPI_SCK); // MOSI, MISO, SCK
RF24 radio(RF_CE, RF_CSN);

unsigned long last_rtcm_rx_ms = 0;
unsigned long last_rf_tx_ms = 0;
unsigned long last_rover_report_ms = 0;

uint8_t rtcm_data[UART_RX_BUFFER_SIZE];
uint8_t buff_data[UART_RX_BUFFER_SIZE];
bool cycle_done = false;
uint16_t rtcm_length = 0;
uint8_t batch_id;
uint32_t start_time = 0;

// ====== NETWORK CONFIG ======
byte mac[] = { 0xDE, 0xAD, 0xBE, 0xEF, 0xFE, 0xED };
IPAddress ip(192, 168, 1, 144);

// ====== SERVER CONFIG ======
IPAddress server(192, 168, 1, 97);   // IP máy chạy simple_api_server.py
const uint16_t serverPort = 8001;
const uint16_t localPort = 8888;
const char* hostHeader = "192.168.1.97";   // hoặc hostname

EthernetUDP Udp;

volatile bool rf_data_event = false;

extern bool uart_idle_flag;

RF_Rover_Report current_report;
volatile bool pending_ethernet_job = false;
volatile uint32_t last_eth_send = 0;

void setup() {
  // 1. Khởi tạo Serial log trước để debug
  
  pinMode(LED_BUILTIN, OUTPUT);

  pinMode(W5500_CS, OUTPUT);
  digitalWrite(W5500_CS, HIGH);
  pinMode(RF_CSN, OUTPUT);
  digitalWrite(RF_CSN, HIGH);

  SerialLog.begin(115200);
  SerialLog.println("System Booting...");

  for(int i=0; i<20; i++) {
    delay(100);
    digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN)); // Nháy led báo đang đợi nguồn
  }

  digitalWrite(LED_BUILTIN, LOW);

  // 3. Khởi tạo UART DMA (RTK module)
  UART_DMA_Init();

  // 4. Khởi tạo LAN (W5500)
#ifdef LAN
  SerialLog.print("Init LAN...");
  LAN_Init(); 
  SerialLog.println("Done.");
#endif

  // 5. Khởi tạo RF (NRF24L01)
  SerialLog.print("Init RF24...");
  pinMode(RF_SPI_IRQ, INPUT_PULLUP);
  RF_Init();
  attachInterrupt(digitalPinToInterrupt(RF_SPI_IRQ), check_radio_irq, FALLING);
  SerialLog.println("Done.");

  // 6. Cấu hình RTK Module 
#ifdef CONFIG_RTK
  SerialLog.println("Configuring RTK...");
  delay(500); 
  if(config_status_survey()) {
    SerialLog.println("RTK Config Success");
  } else {
    SerialLog.println("RTK Config Timeout/Fail (Check Wiring)");
  }
#endif

  digitalWrite(LED_BUILTIN, HIGH);
  rtcm_length = 0;
  SerialLog.println("System Ready!");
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
  delay(50);
  UART_Read((uint8_t*)response, sizeof(response));

  if (strstr(response, RTK_RESPONSE_OK)) {
    result = true;
  }
  SerialLog.print("config_result: ");
  SerialLog.println(result);

  return result;
}

void loop() {
  // put your main code here, to run repeatedly:
  
  // if (radio.available()) {
  //   RF_Rover_Report rpt;
  //   radio.read(&rpt, sizeof(rpt));

  //   digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));
  //   if (rpt.rover_id == 1)
  //     digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));

  //   on_rover_report(rpt);
  //   last_rover_report_ms = millis();
  // }

  process_rf_receive();

  if (pending_ethernet_job && (millis() - last_eth_send > 200)) {
    pending_ethernet_job = false;
    last_eth_send = millis();
    on_rover_report(current_report);
  }

  if (uart_idle_flag) {
    uart_idle_flag = false;
    
    // Đọc toàn bộ cụm dữ liệu IDLE vừa báo
    uint16_t n = UART_Read(buff_data, sizeof(buff_data));
    
    if (n > 0) {
        // 1. Đưa cả cụm vào hàng đợi lọc
      RTCM_Process(buff_data, n);
      last_rtcm_rx_ms = millis();
      cycle_done = false;
#ifdef DEBUG
      SerialLog.print("uart_n=");
      SerialLog.println(n);
#endif
    }
  }

  uint16_t pkg_len = 0;
  while (RTCM_GetPacket(buff_data, &pkg_len)) {
    memcpy(rtcm_data + rtcm_length, buff_data, pkg_len);
    rtcm_length += pkg_len;
  }

  if (!cycle_done
      &&  millis() - last_rf_tx_ms >= 1000 
      && millis() - last_rtcm_rx_ms > 50 
      && millis() - last_rover_report_ms > 50
      ) { 
    start_time = millis();
    send_rtcm_batch(batch_id++);
  #ifdef DEBUG_
    SerialLog.print("Time_send=");
    SerialLog.print(millis() - start_time);
    SerialLog.print(", rtcm_length=");
    SerialLog.println(rtcm_length);
#endif
    
    last_rf_tx_ms = millis();
    cycle_done = true;
    rtcm_length = 0;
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
  // radio.setAutoAck(true); 
  // radio.enableDynamicAck();

  radio.setAutoAck(false); 
  radio.setRetries(0, 0);

  radio.openWritingPipe(ADDR_BASE_TO_ALL);
  for (int i = 0; i < 4; i++) {
    radio.openReadingPipe(i + 1, ADDR_ROVER_TO_BASE[i]);
  }

  radio.startListening();
}

void LAN_Init() {
  pinMode(W5500_RST, OUTPUT);
  pinMode(W5500_CS, OUTPUT);

  digitalWrite(W5500_CS, HIGH);

  digitalWrite(W5500_RST, LOW); delay(50);
  digitalWrite(W5500_RST, HIGH); delay(50);

  SPI.setMOSI(PIN_SPI_MOSI);
  SPI.setMISO(PIN_SPI_MISO);
  SPI.setSCLK(PIN_SPI_SCK);
  SPI.begin();

  Ethernet.init(W5500_CS);

  // if (Ethernet.begin(mac) == 0)
  // {
  //   // Check for Ethernet hardware present
  //   if (Ethernet.hardwareStatus() == EthernetNoHardware) {
  //     SerialLog.println("Ethernet shield was not found.  Sorry, can't run without hardware. :(");
  //   }
  //   if (Ethernet.linkStatus() == LinkOFF) {
  //     SerialLog.println("Ethernet cable is not connected.");
  //   }
  //   Ethernet.begin(mac, ip);
  // }
  // else {
  //   SerialLog.print(" DHCP assigned IP ");
  // }

  if (Ethernet.hardwareStatus() == EthernetNoHardware) {
    SerialLog.println("Ethernet shield was not found.  Sorry, can't run without hardware. :(");
  }
  if (Ethernet.linkStatus() == LinkOFF) {
    SerialLog.println("Ethernet cable is not connected.");
  }
  Ethernet.begin(mac, ip);

  Udp.begin(localPort);

#ifdef DEBUG_
  SerialLog.println(Ethernet.localIP());
#endif
}

// void LAN_Init() {
//   // 1. Cấu hình chân SPI trước khi bắt đầu bất cứ lệnh Ethernet nào
//   SPI.setMOSI(PIN_SPI_MOSI); // Đảm bảo PIN_SPI_MOSI là PA7
//   SPI.setMISO(PIN_SPI_MISO); // PA6
//   SPI.setSCLK(PIN_SPI_SCK);  // PA5
//   SPI.begin();

//   // 2. Reset cứng module W5500
//   pinMode(W5500_RST, OUTPUT);
//   digitalWrite(W5500_RST, LOW);  delay(100); 
//   digitalWrite(W5500_RST, HIGH); delay(200); 

//   // 3. Gán chân CS cho thư viện
//   Ethernet.init(W5500_CS);

//   SerialLog.print("Connecting LAN...");

//   // 4. Khởi tạo với cơ chế Timeout (Sử dụng IP tĩnh nếu DHCP lỗi)
//   // Tham số: mac, ip_tĩnh, dns, gateway, subnet
//   // Ở đây dùng cú pháp rút gọn: Ethernet.begin(mac, ip) để ép dùng IP tĩnh ngay lập tức
//   // Nếu vẫn muốn thử DHCP trước, hãy dùng đoạn code dưới đây:
  
//   bool lan_status = false;
  
//   // Thử dùng IP tĩnh ngay để tránh treo (Khuyên dùng cho Base Station)
//   Ethernet.begin(mac, ip); 
  
//   // Kiểm tra phần cứng xem có phản hồi không
//   if (Ethernet.hardwareStatus() == EthernetNoHardware) {
//     SerialLog.println(" [FAIL] W5500 Not Found!");
//     return; // Thoát hàm để chạy tiếp các phần khác (RF, UART...)
//   }

//   if (Ethernet.linkStatus() == LinkOFF) {
//     SerialLog.println(" [WARN] Cable not connected.");
//   } else {
//     SerialLog.println(" [OK] Connected.");
//     lan_status = true;
//   }

//   // 5. Chỉ khởi động UDP nếu LAN sẵn sàng
//   if (lan_status) {
//     Udp.begin(localPort);
//     SerialLog.print("Local IP: ");
//     SerialLog.println(Ethernet.localIP());
//   }
// }

void check_radio_irq()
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
        radio.read(&current_report, sizeof(current_report));

        if (current_report.rover_id == 1)
        {
          pending_ethernet_job = true;
          digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));
        }
        last_rover_report_ms = millis();
        limit++;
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

void send_rtcm_batch(uint8_t batch_id) {
  radio.stopListening();
  uint8_t total = (rtcm_length + RF_RTCM_CHUNK_DATA_SIZE - 1) / RF_RTCM_CHUNK_DATA_SIZE;

  // 4n + 3 không gửi được vì liên quan đến FIFO, bộ đệm TX có 3 ngăn, boundary
  if (total % 4 == 3) {
    total = total + 1;
  }

  for (uint8_t i = 0; i < total; i++) {
    RF_RTCM_Chunk pkt;
    pkt.type = RF_TYPE_RTCM;
    pkt.batch_id = batch_id;
    pkt.seq = i;
    pkt.total = total;

    memset(pkt.data, 0, RF_RTCM_CHUNK_DATA_SIZE);
    memcpy(pkt.data, &rtcm_data[i * RF_RTCM_CHUNK_DATA_SIZE], min(RF_RTCM_CHUNK_DATA_SIZE, abs(rtcm_length - i * RF_RTCM_CHUNK_DATA_SIZE)));

    if(!radio.write(&pkt, sizeof(pkt))){
      radio.flush_tx();
    }
    delayMicroseconds(100);
  }

  radio.startListening();
}

void on_rover_report(RF_Rover_Report &rpt) {
  StaticJsonDocument<256> doc;
  if (rpt.type == RF_TYPE_PRESS)
  {
    doc["type"] = rpt.type;
    doc["rover_id"] = rpt.rover_id;
  }
  else {
    doc["type"] = rpt.type;
    doc["rover_id"] = rpt.rover_id;
    doc["time"] = rpt.time;
    doc["lon"] = rpt.lon / 1e7;
    doc["lat"] = rpt.lat / 1e7;
    doc["battery"] = rpt.battery;
    doc["modeRTK"] = rpt.modeRTK;
  }

  // 1. Serialize thẳng vào mảng char
  char buffer[256];
  size_t len = serializeJson(doc, buffer, sizeof(buffer));

#ifdef DEBUG_
  SerialLog.print("buffer: ");
  SerialLog.println(buffer);
#endif

#ifdef LAN
  if (len > 0) {
    
    // SPI.setMOSI(ETH_SPI_MOSI);
    // SPI.setMISO(ETH_SPI_MISO);
    // SPI.setSCLK(ETH_SPI_SCK);

    Udp.beginPacket(server, serverPort);
    Udp.write((uint8_t*)buffer, len);
    
    if (Udp.endPacket() == 0) {
      SerialLog.println("Ethernet fail");
    }
  }
#endif
}

// // Hàm nạp dữ liệu từ RF24 vào hàng đợi
// void UART_Write_Queue(uint8_t *pData, uint16_t Size) {
//     for (uint16_t i = 0; i < Size; i++) {
//         uint16_t next = (head + 1) % TX_STORAGE_SIZE;
//         if (next != tail) { // Nếu chưa đầy thì nạp vào
//             tx_storage[head] = pData[i];
//             head = next;
//         }
//     }
// }

// void UART_DMA_Process_TX() {
//     // 1. Kiểm tra xem Stream DMA có đang CHẠY không (bit EN)
//     // Nếu EN = 0 nghĩa là DMA đã gửi xong và tự tắt
//     if (!(DMA1_Stream6->CR & DMA_SxCR_EN)) {
        
//         // 2. Xóa cờ hoàn thành (Transfer Complete) để chuẩn bị lượt mới
//         DMA1->HIFCR = DMA_HIFCR_CTCIF6 | DMA_HIFCR_CHTIF6;

//         // 3. Nếu hàng đợi có dữ liệu
//         if (head != tail) {
//             uint16_t count = 0;
//             // Lấy tối đa 2048 byte hoặc đến khi hết dữ liệu trong hàng đợi
//             while (head != tail && count < 2048) {
//                 dma_active_buffer[count++] = tx_storage[tail];
//                 tail = (tail + 1) % TX_STORAGE_SIZE;
//             }

//             if (count > 0) {
//                 // 4. Nạp cấu hình trực tiếp vào thanh ghi DMA
//                 DMA1_Stream6->M0AR = (uint32_t)dma_active_buffer; // Địa chỉ nguồn
//                 DMA1_Stream6->PAR  = (uint32_t)&USART2->DR;       // Đích là thanh ghi UART DR
//                 DMA1_Stream6->NDTR = count;                       // Số lượng byte
                
//                 // 5. Bật USART2 DMA Transmitter (nếu chưa bật)
//                 USART2->CR3 |= USART_CR3_DMAT;
                
//                 // 6. Kích hoạt DMA Stream 6
//                 DMA1_Stream6->CR |= DMA_SxCR_EN;

//                 // 7. Cập nhật trạng thái HAL để đánh lừa các hàm khác (nếu cần)
//                 huart2->gState = HAL_UART_STATE_READY;
//             }
//         }
//     }
// }