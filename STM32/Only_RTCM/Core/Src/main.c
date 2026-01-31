/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2025 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <string.h>
#include "NRF24.h"
#include "NRF24_reg_addresses.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define NRF_SIZE 32
#define MAX_SIZE 1024
#define GGA_SIZE 200

#define TX
#define Quecte

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
SPI_HandleTypeDef hspi2;

TIM_HandleTypeDef htim3;

UART_HandleTypeDef huart2;
DMA_HandleTypeDef hdma_usart2_rx;
DMA_HandleTypeDef hdma_usart2_tx;

/* USER CODE BEGIN PV */

uint8_t UART_RxBuffer[MAX_SIZE];
volatile uint16_t uart_rx_len = 0;
volatile uint8_t rtcm_ready = 0;

uint8_t addr_base[5] = { 0x10, 0x21, 0x32, 0x43, 0x54 };
uint8_t addr_rover[5] = { 0x10, 0x21, 0x32, 0x43, 0x53 };
uint8_t GGA_SET_COMMAND[18] = { 0x24, 0x50, 0x41, 0x49, 0x52, 0x30, 0x36, 0x32, 0x2C, 0x30, 0x2C, 0x30, 0x31, 0x2A, 0x30, 0x46, 0x0D, 0x0A }; //$PAIR062,0,01*0F
char RESPONSE_MSG[] = "OK\r\n";

uint8_t rtcm_packet_sample[MAX_SIZE] = {
		0xD3, 0x00, 0x13, 0x3E, 0xDD, 0x07, 0x03, 0xFB, 0x92, 0x5C, 0x0E, 0x30, 0x0D, 0x91, 0x3E, 0x15,
		0xE0, 0x04, 0x17, 0x4E, 0xA8, 0x20, 0x92, 0x07, 0xD3, 0xD3, 0x00, 0x7E, 0x43, 0x2D, 0x07, 0x17,
		0x8A, 0xDB, 0x02, 0x00, 0x20, 0x00, 0x28, 0x21, 0x4C, 0x80, 0x00, 0x00, 0x00, 0x20, 0x00, 0x01,
		0x00, 0x77, 0xFD, 0xA1, 0xA8, 0xAA, 0x23, 0xA3, 0x23, 0x2A, 0xA5, 0x22, 0x10, 0xCF, 0xA2, 0xAD,
		0xB0, 0x30, 0xF3, 0x4A, 0x90, 0x67, 0x58, 0xD0, 0x88, 0x0B, 0xFB, 0x9F, 0x97, 0x80, 0x62, 0x4B,
		0xC5, 0x13, 0xB1, 0x99, 0xE6, 0x8F, 0x16, 0x0C, 0x38, 0x18, 0xBD, 0xDF, 0xCB, 0xAF, 0xE1, 0x3E,
		0x6C, 0x68, 0x7A, 0xD3, 0xE2, 0x02, 0xF4, 0xAF, 0xCF, 0xBA, 0xFF, 0xB5, 0x36, 0x04, 0x96, 0xEC,
		0x17, 0xC0, 0x3F, 0x8E, 0x7D, 0xFE, 0xA6, 0xE8, 0x02, 0xE3, 0xA6, 0x11, 0x5A, 0xD0, 0x5E, 0xA5,
		0x5F, 0xB6, 0x9E, 0x80, 0x96, 0x25, 0x98, 0x00, 0x19, 0xFB, 0xB8, 0x01, 0x80, 0x60, 0x24, 0xD3,
		0xA6, 0xB2, 0xD0, 0xC7, 0x04, 0x92, 0x4A, 0xDC, 0x4C, 0x80, 0xFB, 0x74, 0xDD, 0xD3, 0x00, 0x3F,
		0x43, 0xCD, 0x07, 0x25, 0x83, 0x7F, 0xC2, 0x00, 0x20, 0x01, 0xE0, 0x01, 0x00, 0x00, 0x00, 0x00,
		0x00, 0x20, 0x00, 0x00, 0x00, 0x7D, 0x15, 0x21, 0x29, 0x01, 0x39, 0x9C, 0xBA, 0x0E, 0xEE, 0xD9,
		0xD5, 0xFC, 0x30, 0x26, 0xF4, 0x10, 0x97, 0x70, 0x22, 0x1C, 0x3F, 0xDD, 0x28, 0x82, 0x7B, 0x00,
		0x01, 0xF2, 0xD7, 0xDA, 0xE7, 0xD0, 0x00, 0x00, 0x5C, 0xC4, 0x00, 0x5B, 0x92, 0x07, 0xD3, 0x7F,
		0x84, 0x35, 0xD3, 0x00, 0x33, 0x44, 0x6D, 0x07, 0x17, 0x8A, 0xDB, 0x02, 0x00, 0x20, 0x08, 0x00,
		0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x20, 0x00, 0x01, 0x00, 0x7A, 0xA2, 0x82, 0xF0, 0x31, 0x7D,
		0x3F, 0xFF, 0x89, 0xDE, 0xDB, 0xCD, 0x77, 0xF4, 0x2E, 0xE0, 0x2F, 0xA8, 0xFE, 0x0F, 0x95, 0xFD,
		0x03, 0x6C, 0x5D, 0x50, 0x3E, 0xFC, 0x73, 0x00, 0xDD, 0x2A, 0x34, 0xD3, 0x00, 0xB7, 0x46, 0x4D,
		0x07, 0x17, 0x8A, 0x00, 0x42, 0x00, 0x20, 0x1A, 0x44, 0x98, 0x04, 0x87, 0x00, 0x00, 0x02, 0x20,
		0x00, 0x01, 0x00, 0x55, 0x57, 0xFF, 0xF3, 0xBC, 0x0B, 0xCB, 0xE3, 0xB3, 0xDA, 0x72, 0x5A, 0xB2,
		0xB2, 0xAB, 0xC3, 0xDC, 0x0C, 0x7B, 0x41, 0x6B, 0x45, 0x3F, 0xBC, 0x33, 0x32, 0x16, 0xD6, 0xDE,
		0x89, 0xCC, 0xEA, 0x80, 0xFE, 0x88, 0x1C, 0xB1, 0x3D, 0x71, 0x8A, 0x00, 0x42, 0xB6, 0xB0, 0x40,
		0xC2, 0xB8, 0x76, 0xB0, 0xA5, 0x85, 0x31, 0x0A, 0x66, 0x1B, 0xD8, 0x27, 0x7E, 0xE2, 0x4E, 0x1F,
		0x9D, 0x5A, 0xBC, 0x1B, 0x0F, 0x52, 0x1E, 0xA9, 0xF8, 0x1B, 0xE8, 0xD1, 0x36, 0x30, 0xE5, 0x7C,
		0x83, 0xD4, 0xE5, 0xF1, 0x39, 0x10, 0x10, 0x98, 0xDF, 0x58, 0xA4, 0xC0, 0xA2, 0xDB, 0xF0, 0xA7,
		0x37, 0xC8, 0xA3, 0xD0, 0x2C, 0xB2, 0x81, 0x12, 0x87, 0x03, 0x79, 0x84, 0x0F, 0xED, 0x5F, 0x6F,
		0x7D, 0x7E, 0x7D, 0xA6, 0xFA, 0x77, 0x63, 0xF6, 0x83, 0xB0, 0x7A, 0x5F, 0xC2, 0x47, 0x34, 0xFE,
		0xFC, 0xAC, 0x00, 0x2B, 0x20, 0x9A, 0xFD, 0xC0, 0x00, 0x26, 0xF0, 0x27, 0x00, 0x2A, 0x25, 0x83,
		0x33, 0x03, 0xC0, 0x82, 0x2E, 0x40, 0xFB, 0xAE, 0xC5, 0x0A, 0xF0, 0xCE, 0xAA, 0x6F, 0x3E, 0xF3,
		0x2E, 0xCB, 0x14, 0x73, 0x00, 0x67, 0x73, 0x6D, 0xD3, 0x00, 0x41, 0x45, 0xAD, 0x07, 0x17, 0x8A,
		0xDB, 0x00, 0x00, 0x20, 0x29, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x20, 0x00, 0x01, 0x00,
		0x7E, 0xFA, 0xFC, 0xF3, 0x13, 0xBD, 0xF3, 0x40, 0x63, 0xF1, 0x0D, 0x66, 0x60, 0xCD, 0xAC, 0x6E,
		0xB2, 0xE1, 0x1A, 0x06, 0x17, 0xB8, 0x2F, 0x66, 0xC1, 0x99, 0xB9, 0x87, 0xA9, 0x89, 0xEE, 0xA7,
		0x8F, 0xCF, 0x6D, 0xD9, 0x91, 0x91, 0x80, 0x4A, 0xFC, 0x53, 0x3B, 0x30, 0x2A, 0xE3, 0x1F,
		0x24, 0x47, 0x4E, 0x47, 0x47, 0x41, 0x2C, 0x30, 0x37, 0x33, 0x39, 0x33, 0x34, 0x2E, 0x39, 0x30,
		0x30, 0x2C, 0x31, 0x36, 0x30, 0x35, 0x2E, 0x38, 0x34, 0x31, 0x34, 0x39, 0x39, 0x2C, 0x4E, 0x2C,
		0x31, 0x30, 0x38, 0x30, 0x34, 0x2E, 0x35, 0x37, 0x37, 0x33, 0x33, 0x36, 0x2C, 0x45, 0x2C, 0x34,
		0x2C, 0x33, 0x38, 0x2C, 0x30, 0x2E, 0x34, 0x35, 0x2C, 0x33, 0x35, 0x2E, 0x39, 0x2C, 0x4D, 0x2C,
		0x2D, 0x36, 0x2E, 0x30, 0x2C, 0x4D, 0x2C, 0x31, 0x2E, 0x30, 0x2C, 0x33, 0x33, 0x33, 0x35, 0x2A,
		0x37, 0x46, 0x0D, 0x0A };

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_DMA_Init(void);
static void MX_SPI2_Init(void);
static void MX_USART2_UART_Init(void);
static void MX_TIM3_Init(void);
/* USER CODE BEGIN PFP */
void NRF_INIT(void);

uint8_t Send_Large_Data(uint8_t* data, uint16_t size);
uint16_t Get_End_RTCM_Index(uint8_t* packet, uint16_t size, uint16_t start);
uint16_t Get_End_GGA_Index(uint8_t* data, uint16_t size, uint16_t start);
uint8_t Split_N_Send_Large_Data(uint8_t* data, uint16_t size);
uint16_t Combine_Large_Data(uint8_t* data, uint16_t size);
void Send_Response(void);

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
#ifdef TX
uint8_t nrf_tx_data[MAX_SIZE] = {};
#endif

#ifdef RX
volatile uint8_t gga_index = 0;      // Tracks the current index for incoming data
volatile uint8_t data_ready = 0;    // Flag to signal that a string is ready
#endif

uint8_t nrf_rx_packet[NRF_SIZE];
uint8_t nrf_rx_data[MAX_SIZE];
uint16_t nrf_packet_id = 0;

uint8_t rover_gga_message[GGA_SIZE];
uint8_t rover_mode;
volatile uint8_t rtcm_continue = 0;
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_SPI2_Init();
  MX_USART2_UART_Init();
  MX_TIM3_Init();
  /* USER CODE BEGIN 2 */

  NRF_INIT();

  HAL_UART_Receive_DMA(&huart2, UART_RxBuffer, MAX_SIZE);
  __HAL_UART_ENABLE_IT(&huart2, UART_IT_IDLE);

#ifdef Quectel

  //HAL_UART_Transmit(&huart2, GGA_SET_COMMAND, sizeof(GGA_SET_COMMAND) / sizeof(uint8_t), 100);
  HAL_Delay(500); // waiting initial GGA Command

#endif

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {

#ifdef TX

	  nrf24_stop_listen();

	  //Split_N_Send_Large_Data(rtcm_packet_sample, 32);
	  uint8_t result = nrf24_transmit(rtcm_packet_sample, NRF_SIZE);

	  HAL_Delay(1000);
/*
	  if (rtcm_ready > 0){

		  nrf24_stop_listen();

		  Split_N_Send_Large_Data(UART_RxBuffer, uart_rx_len);

		  rtcm_ready = 0;
	  }
*/
#endif

#ifdef RX
	  // NRF Receiver Processing
	  if (rtcm_ready > 0)
	  {
		  memcpy(rover_gga_message, UART_RxBuffer, sizeof(rover_gga_message));

		  uint16_t end_gga_index = Get_End_GGA_Index(rover_gga_message, sizeof(rover_gga_message), 0);

		  if (end_gga_index > 0 && rover_gga_message[0] == '$'){

			  nrf24_stop_listen();

			  Send_Large_Data(rover_gga_message, end_gga_index);

			  int comma_count = 0;
			  for(int j = 0; j < GGA_SIZE; j++){
				  if (rover_gga_message[j] == 0x2C){ // 2C is ','
					  comma_count++;
					  if (comma_count == 6) // from $GNGGA to Rover Mode
					  {
						  rover_mode = rover_gga_message[j + 1];
						  break;
					  }
				  }
			  }
			  memset(rover_gga_message, 0, sizeof(rover_gga_message));
		  }
		  rtcm_ready = 0;
	  }

	  nrf24_listen();

	  if (nrf24_data_available()){

		  nrf24_receive(nrf_rx_packet, sizeof(nrf_rx_packet));

		  memcpy(&nrf_rx_data[nrf_packet_id], nrf_rx_packet, sizeof(nrf_rx_packet) / sizeof(uint8_t));
		  nrf_packet_id += NRF_SIZE;

		  uint8_t rtcm_end = Combine_Large_Data(nrf_rx_data, sizeof(nrf_rx_data));

		  if (rtcm_end > 0){

			  HAL_UART_Transmit_DMA(&huart2, nrf_rx_data, rtcm_end);

			  Send_Response();

			  HAL_Delay(2);

			  nrf_packet_id = 0;
		  }

		  if(nrf_packet_id >= MAX_SIZE){
			  nrf_packet_id = 0;
			  memset(nrf_rx_data, 0, sizeof(nrf_rx_data));
		  }
	  }
#endif

    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = 8;
  RCC_OscInitStruct.PLL.PLLN = 192;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV6;
  RCC_OscInitStruct.PLL.PLLQ = 4;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV4;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief SPI2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_SPI2_Init(void)
{

  /* USER CODE BEGIN SPI2_Init 0 */

  /* USER CODE END SPI2_Init 0 */

  /* USER CODE BEGIN SPI2_Init 1 */

  /* USER CODE END SPI2_Init 1 */
  /* SPI2 parameter configuration*/
  hspi2.Instance = SPI2;
  hspi2.Init.Mode = SPI_MODE_MASTER;
  hspi2.Init.Direction = SPI_DIRECTION_2LINES;
  hspi2.Init.DataSize = SPI_DATASIZE_8BIT;
  hspi2.Init.CLKPolarity = SPI_POLARITY_LOW;
  hspi2.Init.CLKPhase = SPI_PHASE_1EDGE;
  hspi2.Init.NSS = SPI_NSS_SOFT;
  hspi2.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_2;
  hspi2.Init.FirstBit = SPI_FIRSTBIT_MSB;
  hspi2.Init.TIMode = SPI_TIMODE_DISABLE;
  hspi2.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  hspi2.Init.CRCPolynomial = 10;
  if (HAL_SPI_Init(&hspi2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN SPI2_Init 2 */

  /* USER CODE END SPI2_Init 2 */

}

/**
  * @brief TIM3 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM3_Init(void)
{

  /* USER CODE BEGIN TIM3_Init 0 */

  /* USER CODE END TIM3_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM3_Init 1 */

  /* USER CODE END TIM3_Init 1 */
  htim3.Instance = TIM3;
  htim3.Init.Prescaler = 1599;
  htim3.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim3.Init.Period = 2599;
  htim3.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim3.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim3) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim3, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim3, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM3_Init 2 */

  /* USER CODE END TIM3_Init 2 */

}

/**
  * @brief USART2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART2_UART_Init(void)
{

  /* USER CODE BEGIN USART2_Init 0 */

  /* USER CODE END USART2_Init 0 */

  /* USER CODE BEGIN USART2_Init 1 */

  /* USER CODE END USART2_Init 1 */
  huart2.Instance = USART2;
  huart2.Init.BaudRate = 115200;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART2_Init 2 */

  /* USER CODE END USART2_Init 2 */

}

/**
  * Enable DMA controller clock
  */
static void MX_DMA_Init(void)
{

  /* DMA controller clock enable */
  __HAL_RCC_DMA1_CLK_ENABLE();

  /* DMA interrupt init */
  /* DMA1_Stream5_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA1_Stream5_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(DMA1_Stream5_IRQn);
  /* DMA1_Stream6_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA1_Stream6_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(DMA1_Stream6_IRQn);

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
/* USER CODE BEGIN MX_GPIO_Init_1 */
/* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOB, CE_Pin|CSN_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin : PC13 */
  GPIO_InitStruct.Pin = GPIO_PIN_13;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

  /*Configure GPIO pin : PA0 */
  GPIO_InitStruct.Pin = GPIO_PIN_0;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_FALLING;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pins : CE_Pin CSN_Pin */
  GPIO_InitStruct.Pin = CE_Pin|CSN_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pin : PA8 */
  GPIO_InitStruct.Pin = GPIO_PIN_8;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /* EXTI interrupt init*/
  HAL_NVIC_SetPriority(EXTI0_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(EXTI0_IRQn);

  HAL_NVIC_SetPriority(EXTI9_5_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(EXTI9_5_IRQn);

/* USER CODE BEGIN MX_GPIO_Init_2 */
/* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

void NRF_INIT() {
	csn_high();
	nrf24_init();
	nrf24_tx_pwr(_0dbm);
	nrf24_data_rate(_1mbps);
	nrf24_set_channel(78);
	nrf24_set_crc(en_crc, _1byte);
	nrf24_pipe_pld_size(0, NRF_SIZE);

	#ifdef TX

	nrf24_open_tx_pipe(addr_base);
	nrf24_open_rx_pipe(0, addr_rover);

	#endif

	#ifdef RX

	nrf24_open_tx_pipe(addr_rover);
	nrf24_open_rx_pipe(0, addr_base);

	#endif

	HAL_Delay(200);
}

uint16_t Get_End_RTCM_Index(uint8_t* data, uint16_t size, uint16_t start)
{
	uint8_t d3_count = 0;

	uint16_t rtcm_end_id = 0;

	if (start == 0)
		start = 1;

	for (int i = start; i < size - 1; i++){
		if (data[i] == 0xD3 && data[i + 1] == 0x00)
			d3_count++;

		if(d3_count >=5) // && data[i-1] == 0x0D && data[i] == 0x0A)
		{
			rtcm_end_id = i + 1;
			break;
		}
	}

	return rtcm_end_id;
}

uint16_t Get_End_GGA_Index(uint8_t* data, uint16_t size, uint16_t start)
{
	// check start gga

	uint16_t gga_end_id = 0;

	if (start == 0)
		start = 1;

	for (int i = start; i < size; i++){
		if(data[i-1] == 0x0D && data[i] == 0x0A)
		{
			gga_end_id = i + 1;
			break;
		}
	}

	return gga_end_id;
}

/*
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
	if(htim->Instance == TIM3)
	{
		if (ret > 0)
			ret--;
		switch (rover_mode)
		{
			case '0':
				HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET);
			break;
			case '4':
				HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_RESET);
				break;
			case '5':
				interval_mode_5--;
				if (interval_mode_5 == 0){
					interval_mode_5 = INTERVAL_MODE_5;
					HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);
				}
				break;
			default:
				HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);
				break;
		}
	}
}
*/

uint8_t Send_Large_Data(uint8_t* data, uint16_t size)
{
	uint8_t result = 0;
	uint8_t chunk[NRF_SIZE];

	for (uint16_t i = 0; i < size; i += NRF_SIZE) {

		uint16_t packet_size = 0;

		if (size - i < NRF_SIZE){
			packet_size = size - i;
		}
		else{
			packet_size = NRF_SIZE;
		}

		memcpy(chunk, data + i, packet_size * sizeof(uint8_t));

		// Send the 32-byte chunk

		//HAL_UART_Transmit(&huart2, chunk, NRF_SIZE, 5);
		result = nrf24_transmit(chunk, sizeof(chunk));

		while(result == 1){
			// TODO: timer break while
			HAL_Delay(1);

			result = nrf24_transmit(chunk, sizeof(chunk));
		}


		memset(chunk, 0, sizeof(chunk));

		// Short delay if necessary to avoid overload
		HAL_Delay(5);
	}
	return result;
}

uint8_t Split_N_Send_Large_Data(uint8_t* data, uint16_t size)
{
	uint16_t i = 0;
	while (i < size) {
		if (data[i] == 0xD3) {
			if (i + 2 >= size) break;

			int payload_len = ((data[i+1] & 0x03) << 8) | data[i+2];
			int packet_len  = 3 + payload_len + 3;

			if (i + packet_len > size) break; // chưa đủ dữ liệu

			// Copy gói RTCM ra buffer
			uint8_t  rtcm_packet[packet_len];
			memcpy(rtcm_packet, &data[i], packet_len);

			//HAL_UART_Transmit_DMA(&huart2, rtcm_packet, packet_len);

			// TODO: kiểm tra CRC24Q ở đây
			Send_Large_Data(rtcm_packet, packet_len);
			HAL_Delay(5);

			i += packet_len;
		} else {
			i++;
		}
	}
	return 0;
}
/*
uint32_t crc24q(const uint8_t *buf, int len) {
    uint32_t crc = 0;
    for (int i = 0; i < len; i++) {
        crc = ((crc << 8) ^ crc24q_table[((crc >> 16) ^ buf[i]) & 0xFF]) & 0xFFFFFF;
    }
    return crc;
}
*/
uint16_t Combine_Large_Data(uint8_t* data, uint16_t size)
{
	if (size < 6) return 0;

	    if (data[0] != 0xD3) return 0; // check preamble

	    uint16_t length = ((data[1] & 0x03) << 8) | data[2]; // lấy 10 bit length

	    if (size < length + 6) return 0; // chưa đủ dữ liệu

	    /*
	    // CRC trong gói
	    uint32_t crc_recv = (data[length+3] << 16) | (data[length+4] << 8) | data[length+5];

	    // CRC tính lại
	    uint32_t crc_calc = crc24q(data, length+3);

	    if (crc_recv != crc_calc) {
	        return 0;
	    }
	    */

	    return length + 6;
}

void Send_Response()
{
	nrf24_transmit((uint8_t*)RESPONSE_MSG, sizeof(RESPONSE_MSG));
}

void HAL_UART_IDLE_Callback(UART_HandleTypeDef *huart) {
    if (huart->Instance == USART2) {
        __HAL_UART_CLEAR_IDLEFLAG(&huart2);

        uart_rx_len = MAX_SIZE - __HAL_DMA_GET_COUNTER(huart->hdmarx);

        HAL_UART_DMAStop(&huart2);

        rtcm_ready = 1;

        HAL_UART_Receive_DMA(&huart2, UART_RxBuffer, MAX_SIZE);
        __HAL_UART_ENABLE_IT(&huart2, UART_IT_IDLE);
    }
}

void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart) {
    if (huart->Instance == USART2) {
#ifdef TX
    	memset(rover_gga_message, 0, sizeof(rover_gga_message));
#endif
#ifdef RX
    	memset(nrf_rx_data, 0, sizeof(nrf_rx_data));
#endif
    }
}

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}

#ifdef  USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
