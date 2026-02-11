#pragma once

#ifndef CONFIG_H
#define CONFIG_H

#include <SPI.h>
#include <RF24.h>
#include <nRF24L01.h>

#include <Ethernet.h>
#include <EthernetUdp.h>

#include <ArduinoJson.h>
#include <Arduino.h>
#include "stm32f4xx_hal.h"

// macro 
#define DEBUG_
#define CONFIG_RTK_
#define LAN

#undef PIN_SPI_MOSI
#undef PIN_SPI_MISO
#undef PIN_SPI_SCK
#undef PIN_SPI_SS
#define PIN_SPI_MOSI  PA7
#define PIN_SPI_MISO  PA6
#define PIN_SPI_SCK   PA5
#define PIN_SPI_SS    PA4 

#define W5500_CS PA4
#define W5500_RST PB0

// pin STM32F411
#define LED_BUILTIN PA12

#define RF_CE   PB2
#define RF_CSN  PB10
#define RF_SPI_MOSI PB15
#define RF_SPI_MISO PB14
#define RF_SPI_SCK PB13

// ipx board
// #define LED_BUILTIN PC13
// #define RF_CE   PA12
// #define RF_CSN  PA11
// #define RF_SPI_MOSI PB15
// #define RF_SPI_MISO PB14
// #define RF_SPI_SCK PB10

#define RF_SPI_IRQ PA8

#define RF_CHANNEL 124

// rf 
#define RF_TYPE_RTCM 0xA1
#define RF_TYPE_ROVER 0xB1
#define RF_TYPE_PRESS 0xB2
#define RTCM_IDLE_GAP_MS 50
#define RF_RTCM_CHUNK_DATA_SIZE 26
const uint64_t ADDR_BASE_TO_ALL = 0xAABBCCDD11LL;
const uint64_t ADDR_ROVER_TO_BASE[] = {
  0xAABBCCDD21LL,
  0xAABBCCDD22LL,
  0xAABBCCDD23LL,
  0xAABBCCDD24LL,
};

struct RF_RTCM_Chunk {
  uint8_t type;      // 0xA1
  uint8_t batch_id;  // tăng mỗi 2s
  uint8_t seq;
  uint8_t total;
  uint8_t data[RF_RTCM_CHUNK_DATA_SIZE];
};

struct RF_Rover_Report {
  uint8_t type;       // 0xB1 (Nhãn nhận diện)
  uint8_t base_id;    // ID của Base (thường là 1)
  uint8_t rover_id;   // ID của Rover
  uint32_t time;      // Thời gian GPS (HHMMSS)
  int32_t lat;        // Vĩ độ nhân 10^7
  int32_t lon;        // Kinh độ nhân 10^7
  uint8_t battery;    // Phần trăm pin
  uint8_t modeRTK;    // Chế độ RTK (0, 1, 2, 4, 5...)
};

// uart
#define UART_RX_BUFFER_SIZE 4096
#define UDP_PAYLOAD_BUFF_SIZE 256

// rtk config cmd
const char RTK_RESPONSE_OK[] = "OK";
const char STATUS_OF_THE_SURVEY_IN_CMD[] = "$PQTMCFGSVIN,W,2,0,0,-1901933.710,5827121.980,1757093.330*11\r\n";
const char SAVE_CMD[] = "$PQTMSAVEPAR*5A\r\n";

#endif 