
#include "uart_dma.h"
#include "rtcm_parser.h"
#include "nrf.h"

RF24 radio(PB2, PB10); // CE, CSN

uint8_t rx_data[RTCM_BUFFER_SIZE];
uint8_t rtcm_packet[RTCM_BUFFER_SIZE];
uint16_t rtcm_len = 0;

SPIClass spi2(PB15, PB14, PB13); // MOSI, MISO, SCK
HardwareSerial SerialLog(RXD2, TXD2);

void setup() {
  SerialLog.begin(115200);  
  pinMode(LED_BUILTIN, OUTPUT);

  UART_DMA_Init();
  NRF_Init(&radio, BASE_ADDR, ROVER_ADDR, &spi2);
  SerialLog.println("RTCM DMA + nRF24 Advanced ready");

  delay(500);
}

void loop() {
  uint16_t n = UART_Read(rx_data, sizeof(rx_data));

  if (n > 0) {
    RTCM_Process(rx_data, n);

    while (RTCM_GetPacket(rtcm_packet, &rtcm_len)) {
#ifdef DEBUG
      SerialLog.print("RTCM packet len = ");
      SerialLog.println(rtcm_len);
      //SerialLog.write(rtcm_packet, rtcm_len);
#endif

      RtcmPacket packet;
      memcpy(packet.data, rtcm_packet, rtcm_len);
      packet.len = rtcm_len;
      if (!NRF_Send(&packet))
      {
        digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN)); // Đảo trạng thái LED
      }
    }
  }
}
