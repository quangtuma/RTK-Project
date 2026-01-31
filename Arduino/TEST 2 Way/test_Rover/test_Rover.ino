
/*
 * VCC - 3.3v
 * GND - GND
 * CSN - 8
 * CE - 7
 * SCK - 13
 * MOSI - 11
 * MISO - 12
 */

#include <SPI.h>
#include <HardwareSerial.h>
#include <nRF24L01.h>
#include <RF24.h>
#include <string.h>
#include "uart_dma.h"
#include "nrf.h"
#include "config.h"

// #define RXD2 PA3
// #define TXD2 PA2
// HardwareSerial Serial22(RXD2, TXD2);

SPIClass spi2(PB15, PB14, PB13); // MOSI, MISO, SCK
RF24 radio(PB2, PB10); // CE, CSN
// SPIClass spi2(PB15, PB14, PB10); // MOSI, MISO, SCK
// RF24 radio(PB12, PB13); // CE, CSN

uint8_t response[] = "hello";

uint8_t rx_buffer[MAX_ROVER_DATA_SIZE];
uint16_t rx_size = 0;
uint16_t rtcm_count = 0;

void setup() 
{
  Serial.begin(115200);  
  pinMode(LED_BUILTIN, OUTPUT);

  //UART_DMA_Init();
  NRF_Init(&radio, BASE_ADDR, ROVER_ADDR, &spi2);
  Serial.println("RTCM DMA + nRF24 Advanced ready");

  delay(500);
}

volatile unsigned long lastTime = 0;

void loop() 
{
  NRF_Receive(rx_buffer, &rx_size);

  if (rx_size > 0)
  {
    rtcm_count++;
    
    Serial.write(rx_buffer, rx_size);
    rx_size = 0;
    if (rtcm_count >= 6)
    {
      delay(5);
      RtcmPacket rtcm_packet;
      rtcm_packet.len = sizeof(response);
      memcpy(rtcm_packet.data, response, sizeof(response));
      NRF_SwitchMode(TX_MODE);
      if (NRF_Send(&rtcm_packet))
        digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));
      rtcm_count = 0;
    }
  }
}

