#include "uart_dma.h"
#include "nrf.h"

SPIClass spi2(PB15, PB14, PB13); // MOSI, MISO, SCK
RF24 radio(PB2, PB10); // CE, CSN

uint8_t rx_buffer[MAX_ROVER_DATA_SIZE];
uint16_t rx_size = 0;
uint16_t rtcm_count = 0;

void setup() {
  Serial.begin(115200);  
  pinMode(LED_BUILTIN, OUTPUT);

  NRF_Init(&radio, BASE_ADDR, ROVER_ADDR, &spi2);
  Serial.println("RTCM DMA + nRF24 Advanced ready");

  delay(500);
}

void loop() {
  NRF_Receive(rx_buffer, &rx_size);

  if (rx_size > 0)
  {
    if (rx_buffer[0] == 0xD3)
      rtcm_count++;
    
    Serial.write(rx_buffer, rx_size);
    rx_size = 0;
    if (rtcm_count >= 6)
    {
      NRF_SendAck();
      digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));
      rtcm_count = 0;
    }
  }
}
