#pragma once
#ifndef UART_DMA_H
#define UART_DMA_H

#include <Arduino.h>
#include "stm32f4xx_hal.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define UART_RX_BUFFER_SIZE 1024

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

void UART_DMA_Init(void);
uint16_t UART_Read(uint8_t *dest, uint16_t maxlen);
HAL_StatusTypeDef UART_Write(uint8_t *pData, uint16_t Size);

#ifdef __cplusplus
}
#endif

#endif
