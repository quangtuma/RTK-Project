#include "nrf.h"

extern HardwareSerial SerialLog;
RF24 pRadio;

void NRF_Init(RF24 *radio, const byte base_addr[6], const byte rover_addr[6], SPIClass* spi)
{
    pRadio = *radio;
    if (!pRadio.begin(spi)) {
        SerialLog.println("Init RF24 Failed");
    }
    pRadio.openWritingPipe(rover_addr);
    pRadio.openReadingPipe(1, base_addr);
    pRadio.setPALevel(RF24_PA_MAX);
    pRadio.setChannel(80);
    pRadio.setDataRate(RF24_250KBPS);
    pRadio.startListening();

    if (!pRadio.available())
    {
        SerialLog.println("Don't connect to TX...!!");
        SerialLog.println("Waiting.......");
    }
}

uint8_t NRF_Send(RtcmPacket *packet)
{
  if (packet->len == 0) return 0;

  uint8_t total = (packet->len + RF_CHUNK_SIZE - 1) / RF_CHUNK_SIZE;  
  RFPacket pkt;

  for (uint8_t i = 0; i < total; i++) {
    pkt.seq = i;
    pkt.total = total;

    uint8_t chunk_size = min((uint16_t)RF_CHUNK_SIZE, (uint16_t)(packet->len - i * RF_CHUNK_SIZE));
    memcpy(pkt.data, &packet->data[i * RF_CHUNK_SIZE], chunk_size);
    if (chunk_size < RF_CHUNK_SIZE) memset(pkt.data + chunk_size, 0, RF_CHUNK_SIZE - chunk_size);

    bool success = pRadio.write(&pkt, sizeof(pkt));

#ifdef DEBUG
    SerialLog.print("TX: seq=");
    SerialLog.print(i);
    SerialLog.print("/");
    SerialLog.print(total);
    SerialLog.print(" ret=");
    SerialLog.println(success ? "OK" : "FAIL");
#endif

    if (!success) {
        pRadio.flush_tx();       
        return 0;
    }
    delay(2);
  }

  memset(packet->data, 0, RF_CHUNK_SIZE);
  packet->len = 0;
  return 1;
}