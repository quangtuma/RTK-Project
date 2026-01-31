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
#include "stdio.h"
#include "string.h"

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define SLAVE

#define MAX_PACKET_SIZE 200

#define MAX_DATA_LENGTH 200

#define LED GPIO_PIN_13
#define LINK GPIO_PIN_14
#define PORT_IO GPIOC

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
UART_HandleTypeDef huart2;
DMA_HandleTypeDef hdma_usart2_rx;

/* USER CODE BEGIN PV */
const char connected_msg[] = "\r\nSTA:connect";
const char end_buffer[] = "\r\n\r\n";

/* test
uint8_t send_data_hello[] = { 'H', 'e', 'l', 'l', 'o' };
uint8_t send_data_buffer[] = { 'H', 'e', 'l', 'l', 'o', 0, '\r', '\n' };
uint8_t receiver_data_buffer[MAX_PACKET_SIZE] = {0};
*/

uint8_t receiver_packet_buffer[MAX_PACKET_SIZE] = {0};

#ifdef MASTER
uint8_t send_data_buffer[MAX_DATA_LENGTH] = {0};
uint8_t receiver_data_buffer[MAX_PACKET_SIZE];
#else
uint8_t send_data_buffer[MAX_PACKET_SIZE] = {0};
uint8_t receiver_data_buffer[MAX_DATA_LENGTH];
#endif

uint16_t buffer_size = 0;
uint32_t last_time = 0;
uint16_t temp_packet_id = 0;

typedef enum
{
	Disconnected = 0,
	Connected
} ConnectStatus;

ConnectStatus Status = Disconnected;
uint16_t size = 0;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_DMA_Init(void);
static void MX_USART2_UART_Init(void);
/* USER CODE BEGIN PFP */


uint8_t Check_End_Data()
{
	uint16_t sizeoff = sizeof(receiver_data_buffer) - sizeof(end_buffer);
	if(memcmp(receiver_data_buffer + sizeoff,
			end_buffer, sizeof(end_buffer)) == 0){
		return 1;
	}
	else
		return 0;
}

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
	if(GPIO_Pin == LINK){
		if (HAL_GPIO_ReadPin(PORT_IO, LINK) == GPIO_PIN_SET)
		{
			Status = Disconnected;
		}
		else
		{
			Status = Connected;
		}
	}
}

void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
	if (huart->Instance == USART2)
	{
	    HAL_UARTEx_ReceiveToIdle_DMA(&huart2, receiver_data_buffer, MAX_PACKET_SIZE);
	    __HAL_DMA_DISABLE_IT(&hdma_usart2_rx, DMA_IT_HT);
	    size = Size;

	    /*
	    memcpy(&receiver_data_buffer[temp_packet_id], receiver_packet_buffer, Size);
	    temp_packet_id += Size;

		if (Check_End_Data() == 1){
			temp_packet_id = 0;
	    	memset(receiver_data_buffer, 0, sizeof(receiver_data_buffer));
	    	HAL_GPIO_TogglePin(PORT_IO, LED);
	    }
	    */

	    /* test */
	    if (memcmp(send_data_buffer, receiver_data_buffer, sizeof(send_data_buffer)) == 0){
	    	memset(receiver_data_buffer, 0, sizeof(receiver_data_buffer));
	    	HAL_GPIO_TogglePin(PORT_IO, LED);
		}
	}
}

void Send_Packet_Byte(uint8_t *data, uint16_t size_of_data){

	uint8_t chunk[MAX_PACKET_SIZE];

	for (uint16_t i = 0; i < size_of_data; i += MAX_PACKET_SIZE) {

		uint16_t packet_size = 0;

		if (size_of_data - i < MAX_PACKET_SIZE){
			packet_size = size_of_data - i;
		}
		else{
			packet_size = MAX_PACKET_SIZE;
		}

		memcpy(chunk, data + i, packet_size * sizeof(uint8_t));

		HAL_UART_Transmit(&huart2, chunk, sizeof(packet_size), 50);

		memset(chunk, 0, sizeof(chunk));

		// Short delay if necessary to avoid overload
		HAL_Delay(150);
	}
}

void Init_Send_Data_Buffer(){

	for (uint16_t i = 1; i < sizeof(send_data_buffer) - 4; i++)
	{
		send_data_buffer[i] = send_data_buffer[i-1] + 1;
	}

	// add end of buffer
	memcpy(send_data_buffer + sizeof(send_data_buffer) - sizeof(end_buffer), end_buffer, sizeof(end_buffer));

}

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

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
  MX_USART2_UART_Init();
  /* USER CODE BEGIN 2 */

  Init_Send_Data_Buffer();
  HAL_UARTEx_ReceiveToIdle_DMA(&huart2, receiver_data_buffer, MAX_PACKET_SIZE);
  __HAL_DMA_DISABLE_IT(&hdma_usart2_rx, DMA_IT_HT);

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */

	  if (Status == Disconnected){
		  continue;
	  }

	  uint32_t current_time = HAL_GetTick(); // Get milliseconds since start

	  // Execute every 500ms without blocking
	  if (current_time - last_time >= 1000) {
		  last_time = current_time;

		  //Send_Packet_Byte(send_data_buffer, sizeof(send_data_buffer));

		  //HAL_UART_Transmit(&huart2, send_data_buffer, sizeof(send_data_buffer), 50);
/*
		  for(uint8_t i = 0; i < 5; i++){
			  HAL_UART_Transmit(&huart2, send_data_buffer, sizeof(send_data_buffer), 50);
			  HAL_Delay(120);
		  }
*/
		  for(uint8_t i = 0; i < 12; i++){
			  HAL_UART_Transmit(&huart2, send_data_buffer, sizeof(send_data_buffer), 50);
			  HAL_Delay(80);
		  }
	  }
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
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK)
  {
    Error_Handler();
  }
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
  huart2.Init.BaudRate = 460800;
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

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(LED_GPIO_Port, LED_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin : LED_Pin */
  GPIO_InitStruct.Pin = LED_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(LED_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : LINK_Pin */
  GPIO_InitStruct.Pin = LINK_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING_FALLING;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(LINK_GPIO_Port, &GPIO_InitStruct);

  /* EXTI interrupt init*/
  HAL_NVIC_SetPriority(EXTI15_10_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(EXTI15_10_IRQn);

/* USER CODE BEGIN MX_GPIO_Init_2 */
/* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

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
