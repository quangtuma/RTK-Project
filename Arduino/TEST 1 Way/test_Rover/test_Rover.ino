
/*
 * https://maniacbug.github.io/RF24/classRF24.html
 * 
 * VCC - 3.3v
 * GND - GND
 * CSN - 8
 * CE - 7
 * SCK - 13
 * MOSI - 11
 * MISO - 12
 */
#include <string.h>
#include "config.h"
#include "nrf.h"

HardwareSerial SerialLog(RXD2, TXD2);

SPIClass spi2(PB15, PB14, PB13); // MOSI, MISO, SCK
RF24 radio(PB2, PB10); // CE, CSN
// SPIClass spi2(PB15, PB14, PB10); // MOSI, MISO, SCK
// RF24 radio(PB12, PB13); // CE, CSN

uint8_t rtcm_buffer[RTCM_BUFFER_SIZE];
uint16_t rtcm_index = 0;
uint8_t expected_total = 0;
uint8_t received_count = 0;
uint8_t fail_count = 0;

void setup() 
{  
  SerialLog.begin(115200);
  pinMode(LED_BUILTIN, OUTPUT);

  SerialLog.println("Ready.......");
  if (!radio.begin(&spi2)) {
    SerialLog.println("Init RF24 Failed");
    while (1);
  }
  
  radio.openReadingPipe(1, BASE_ADDR);
  //Lệnh openReadingPipe có số đường truyền từ 0-5
  //Nhưng đường 0 đã được dùng cho ghi (mặc định)
  //Vì vậy chỉ dùng 1-5, nếu dùng không sẽ bị chồng lấn
  //Mở 1 kênh có địa chỉ 12345 trên đường truyền 1
  //kênh này chỉ đọc data trên địa chỉ 12345   
  radio.setPALevel(RF24_PA_MAX);
  radio.setChannel(80);
  radio.setDataRate(RF24_250KBPS);
  // radio.setAutoAck(false);
  // radio.setRetries(0,0);  // bỏ retry mặc định
  radio.startListening();
  
  if (!radio.available())
  {
    SerialLog.println("Don't connect to TX...!!");
    SerialLog.println("Waiting.......");
  }
}

void loop() 
{
  if (radio.available()) 
  {
    uint8_t nhan[RF_CHUNK_SIZE + 2]; //30 là số kí tự trong mảng
    radio.read(&nhan, sizeof(nhan));

    RFPacket packet;
    packet.seq = nhan[0];
    packet.total = nhan[1];
    memcpy(packet.data, &nhan[2], RF_CHUNK_SIZE);

#ifdef DEBUG
    SerialLog.print("RX: seq=");
    SerialLog.print(packet.seq);
    SerialLog.print("/");
    SerialLog.println(packet.total);
#endif

    receiveRFPacket(&packet);
  }
}

void receiveRFPacket(RFPacket *pkt) {
  // Nếu packet đầu tiên → reset buffer
  if (pkt->seq == 0) {
    rtcm_index = 0;
    expected_total = pkt->total;
    received_count = 0;
  }

  // Copy payload vào buffer
  memcpy(&rtcm_buffer[rtcm_index], pkt->data, sizeof(pkt->data));
  rtcm_index += sizeof(pkt->data);

  received_count++;

  // Nếu đủ số packet → hoàn thành 1 bản tin RTCM
  if (received_count == expected_total) {
#ifdef DEBUG
    SerialLog.print("RTCM packet received, size=");
    SerialLog.println(rtcm_index);
#endif
    // check header
    if (rtcm_buffer[0] == 0xD3) {
      uint16_t length = ((rtcm_buffer[1] & 0x03) << 8) | rtcm_buffer[2];

#ifdef DEBUG
      SerialLog.print("RTCM message length = ");
      SerialLog.println(length);
#endif
      // Kiểm tra đủ toàn bộ bản tin chưa (length + header + CRC = length+6)
      if (rtcm_index >= length + 6) {
        //SerialLog.println("Full RTCM received!");
        SerialLog.write(rtcm_buffer, rtcm_index);    
        digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN)); // Đảo trạng thái LED
        // char modeArray[] = "ok";
        // radio.write(&modeArray, sizeof(modeArray));
      }
      else {
        SerialLog.print("fail count: ");
        SerialLog.println(fail_count);
      }
    }
  }
}
