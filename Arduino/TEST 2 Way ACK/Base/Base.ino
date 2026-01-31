#include "nrf.h"
#include "rtcm_parser.h"
#include "uart_dma.h"


SPIClass spi2(PB15, PB14, PB13); // MOSI, MISO, SCK
RF24 radio(PB2, PB10); // CE, CSN

#define MAX_RTCM 6
RtcmPacket full_rtcm[MAX_RTCM];

uint8_t rx_data[RTCM_BUFFER_SIZE];
uint8_t rtcm_packet[RTCM_BUFFER_SIZE];
uint16_t rtcm_len = 0;
volatile uint8_t rtcm_count = 0;
volatile uint8_t is_send = 0;

void setup() {
  Serial.begin(115200);   // UART nhận RTCM từ GPS Base
  radio.begin();  
  pinMode(LED_BUILTIN, OUTPUT);

  UART_DMA_Init();
  NRF_Init(&radio, BASE_ADDR, ROVER_ADDR, &spi2);
  Serial.println("RTCM DMA + nRF24 Advanced ready");
}

void loop() {
  uint16_t data_size = UART_Read(rx_data, sizeof(rx_data));
  if (data_size > 0)
  {
    CombineRtcm(data_size);
  }
}

unsigned long lastTime = 0;

void CombineRtcm(uint16_t size)
{
  lastTime = millis();
  RTCM_Process(rx_data, size);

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
      Serial.print("UART time: ");
      Serial.println(millis()- lastTime);
      lastTime = millis();
      for (int i = 0; i < MAX_RTCM; i++)
      {
        if (!NRF_Send(&full_rtcm[i])) {}
      }

      Serial.print("Send RF time: ");
      Serial.println(millis() - lastTime);      
      lastTime = millis();

      if (NRF_IsAck()) {
        uint8_t roverStatus[30];
        radio.read(&roverStatus, 30);

        // for (int i = 0; i < 30; i++)
        //   Serial.print(roverStatus[i]);
        // Serial.println();
        digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));
        is_send++;
        rtcm_count = 0;
      }
    }

  // if (is_send == 2) {
  //   lastTime = millis();
  //   for (int i = 0; i < MAX_RTCM; i++)
  //     if (!NRF_Send(&full_rtcm[i])) {}

  //   Serial.print("RF time: ");
  //   Serial.println(millis() - lastTime);

  //   is_send = 0;
  //    if (NRF_IsAck())
  //       digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));
  }
}