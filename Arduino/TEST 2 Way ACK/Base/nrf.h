#pragma once

#ifndef NRF_H
#define NRF_H

#include <RF24.h>
#include <SPI.h>
#include "config.h"
#include <stdio.h>

extern SPI_HandleTypeDef hspiX;

typedef struct {
    uint8_t data[RTCM_BUFFER_SIZE];
    uint16_t len;
} RtcmPacket;

typedef struct {
    uint8_t seq;
    uint8_t total;
    uint8_t data[RF_CHUNK_SIZE];
} RFPacket;

void NRF_Init(RF24 *radio, const byte base_addr[6], const byte rover_addr[6], SPIClass* spi);
uint8_t NRF_Send(RtcmPacket *packet);
uint8_t NRF_Receive(uint8_t *buff, uint16_t *size);
void NRF_SwitchMode(uint8_t mode);
bool NRF_IsAck();

#endif