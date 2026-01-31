#include "nrf.h"

RF24 *pRadio;

uint8_t received_buff[RF_CHUNK_SIZE];
volatile uint16_t buff_index = 0;
volatile uint8_t expected_total = 0;
volatile uint8_t received_count = 0;

void NRF_Init(RF24 *radio, const byte base_addr[6], const byte rover_addr[6], SPIClass* spi)
{
    pRadio = radio;
    if (!pRadio->begin(spi)) {
        Serial.println("Init RF24 Failed");
    }
    pRadio->openWritingPipe(base_addr);
    pRadio->openReadingPipe(1, rover_addr);
    pRadio->setPALevel(RF24_PA_MAX);
    pRadio->setChannel(111);
    pRadio->setDataRate(RF24_250KBPS);
    pRadio->enableAckPayload();
    pRadio->setRetries(5, 10);

    if (!pRadio->available())
    {
      Serial.println("Don't connect to RX...!!");
      Serial.println("Waiting.......");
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

    bool success = pRadio->write(&pkt, sizeof(pkt));

#ifdef DEBUG
    Serial.print("TX: seq=");
    Serial.print(i);
    Serial.print("/");
    Serial.print(total);
    Serial.print(" ret=");
    Serial.println(success ? "OK" : "FAIL");
#endif

    if (!success) {
        pRadio->flush_tx();    
        //return 0;
    }
    delay(2);
  }

  memset(packet->data, 0, RF_CHUNK_SIZE);
  packet->len = 0;
  return 1;
}

uint8_t NRF_Receive(uint8_t *buff, uint16_t *size)
{
  uint8_t recBuf[MAX_ROVER_DATA_SIZE];

  pRadio->startListening();

  if(!pRadio->available())
  { return 0; }

  pRadio->read(&recBuf, sizeof(recBuf));

  RFPacket packet;
  packet.seq = recBuf[0];
  packet.total = recBuf[1];
  memcpy(packet.data, &recBuf[2], RF_CHUNK_SIZE);

  if (packet.seq == 0) { 
    buff_index = 0;
    expected_total = packet.total;
    received_count = 0;
  }

  memcpy(&received_buff[buff_index], packet.data, sizeof(packet.data));
  buff_index += sizeof(packet.data);

  received_count++;

  if (received_count == expected_total) {
    *size = buff_index;
    memcpy(buff, received_buff, buff_index);
    return 1;
  }
}

void NRF_SwitchMode(uint8_t mode)
{
  if (mode == TX_MODE)
    pRadio->stopListening();
  else if (mode == RX_MODE)
    pRadio->startListening();
}

bool NRF_IsAck()
{
  return pRadio->isAckPayloadAvailable();
}
