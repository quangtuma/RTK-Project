#pragma once
#ifndef UART_DMA_H
#define UART_DMA_H

#include "configs.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void UART_DMA_Init(void);
uint16_t UART_Read(uint8_t *dest, uint16_t maxlen);
HAL_StatusTypeDef UART_Write(uint8_t *pData, uint16_t Size);

#ifdef __cplusplus
}
#endif

#endif
