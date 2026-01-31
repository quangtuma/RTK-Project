#pragma once

#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>
#include "stm32f4xx_hal.h"
#include <ArduinoJson.h>

#define RF_CHUNK_SIZE 30
#define RTCM_BUFFER_SIZE 2048
#define MAX_ROVER_DATA_SIZE RF_CHUNK_SIZE + 2
#define TX_MODE 0
#define RX_MODE 1

#define LED_BUILTIN PC13
#define DEBUG_

const byte BASE_ADDR[6] = "12345";
const byte ROVER_ADDR[6] = "54321";

#endif 