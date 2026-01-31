#pragma once
#ifndef UART_DMA_H
#define UART_DMA_H

#include <nRF24L01.h>
#include <RF24.h>
#include <stdint.h>
#include <SPI.h>
#include "config.h"

#ifdef __cplusplus
extern "C" {
#endif

void UART_DMA_Init(void);
uint16_t UART_Read(uint8_t *dest, uint16_t maxlen);
void UART_RTK_Setting();

#ifdef __cplusplus
}
#endif

#endif
