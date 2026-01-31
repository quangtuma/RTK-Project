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

#include "NRF24.h"
#include "NRF24_reg_addresses.h"
#include "string.h"
#include "stdint.h"
#include "stdbool.h"
#include "stdio.h"

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

#define FRAG_DATA_SIZE   24
#define FRAG_SIZE   30

#pragma pack(push,1)
typedef struct {
  uint16_t msg_id;
  uint8_t total;     // total fragments
  uint8_t seq;       // sequence number
  uint8_t chunk_len; // valid bytes in data (<= FRAG_DATA_SIZE)
  uint8_t flags;     // reserved
  uint8_t data[FRAG_DATA_SIZE];
} rf_packet_t;
#pragma pack(pop)

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

#define MODE_TX
#define DMA_BUF_LEN    2048
#define RING_BUF_LEN   4096
#define RTCM_MAX_LEN   1024
#define RF_RETRY_MAX   6
#define RF_FRAGMENT_GAP_MS 3  // tune: 5..20

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
SPI_HandleTypeDef hspi2;

UART_HandleTypeDef huart2;
DMA_HandleTypeDef hdma_usart2_rx;
DMA_HandleTypeDef hdma_usart2_tx;

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_DMA_Init(void);
static void MX_SPI2_Init(void);
static void MX_USART2_UART_Init(void);
/* USER CODE BEGIN PFP */

static void NRF_Init(void);
/* DMA circular buffer written by UART DMA */
static uint8_t uart_dma_buf[DMA_BUF_LEN];

/* Ring buffer (software) */
static uint8_t ringBuf[RING_BUF_LEN];
static volatile uint32_t ringHead = 0; // write index
static volatile uint32_t ringTail = 0; // read index

/* helper macros for ring buffer */
static inline uint32_t ring_next(uint32_t idx) { return (idx + 1) % RING_BUF_LEN; }
static inline uint32_t ring_available() {
    if (ringHead >= ringTail) return ringHead - ringTail;
    return RING_BUF_LEN - (ringTail - ringHead);
}

/* Forward prototypes */
void UART_DMA_Start(void);
void USART2_IRQHandler(void); // ensure this calls HAL_UART_IRQHandler and IDLE handling
void uart_idle_callback(void);
static void ring_write_block(const uint8_t *data, uint32_t len);
static uint8_t ring_peek(uint32_t offset);
static uint8_t ring_pop(void);
void process_ring_buffer(void);
void process_ring_buffer_test(void);
bool send_rtcm_reliable(const uint8_t *msg, uint16_t len, uint16_t msg_id);
void receive_rf_packet(rf_packet_t *packet);

uint8_t RTCM_SAMPLE[] = {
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
		0x8F, 0xCF, 0x6D, 0xD9, 0x91, 0x91, 0x80, 0x4A, 0xFC, 0x53, 0x3B, 0x30, 0x2A, 0xE3, 0x1F };

char data_test[10] = "hello";

uint8_t rx_rtcm_buffer[RTCM_MAX_LEN];
uint16_t rx_rtcm_index = 0;
uint8_t rx_expected_total = 0;
uint8_t rx_received_count = 0;
uint8_t rx_fail_count = 0;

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
  NRF_Init();

  HAL_UART_Receive_DMA(&huart2, uart_dma_buf, DMA_BUF_LEN);
  __HAL_UART_ENABLE_IT(&huart2, UART_IT_IDLE); // enable IDLE interrupt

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
  /* USER CODE BEGIN 2 */

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
#ifdef MODE_TX
	  //process_ring_buffer_test();

	  uint8_t ret = nrf24_transmit((uint8_t*)data_test, sizeof(data_test));
	  if (ret == 0)
	  {
		  HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);
	  };
	  HAL_Delay(1000);
#else

	  nrf24_listen();
	  uint8_t ret = nrf24_data_available();
	  if (ret == 1){

		  HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);

		  uint8_t nrf_rx_packet[FRAG_SIZE] = { 0 };
		  nrf24_receive(nrf_rx_packet, FRAG_SIZE);

		  rf_packet_t packet;
		  packet.msg_id = ((uint16_t)nrf_rx_packet[0] << 8) | nrf_rx_packet[1];
		  packet.total = nrf_rx_packet[2];
		  packet.seq = nrf_rx_packet[3];
		  packet.chunk_len = nrf_rx_packet[4];

		  memcpy(packet.data, &nrf_rx_packet[5], FRAG_DATA_SIZE);
		  receive_rf_packet(&packet);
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
  RCC_OscInitStruct.PLL.PLLN = 80;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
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
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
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

  /*Configure GPIO pins : CE_Pin CSN_Pin */
  GPIO_InitStruct.Pin = CE_Pin|CSN_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pin : IRQ_Pin */
  GPIO_InitStruct.Pin = IRQ_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_FALLING;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(IRQ_GPIO_Port, &GPIO_InitStruct);

  /* EXTI interrupt init*/
  HAL_NVIC_SetPriority(EXTI9_5_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(EXTI9_5_IRQn);

/* USER CODE BEGIN MX_GPIO_Init_2 */
/* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

static void NRF_Init(void)
{
	csn_high();
	nrf24_init();
	nrf24_tx_pwr(_1mbps);
	nrf24_data_rate(_250kbps);
	nrf24_set_channel(68);
	nrf24_set_crc(en_crc, _1byte);
	nrf24_pipe_pld_size(0, FRAG_SIZE);

	uint8_t addr[5] = { 1, 2, 3, 4, 5 };
	nrf24_open_tx_pipe(addr);
	nrf24_open_rx_pipe(0, addr);

#ifdef MODE_TX
	nrf24_stop_listen();
#else
	nrf24_listen();
#endif
}

/* Called when IDLE detected - minimal work: copy new bytes from DMA buffer to ring buffer */
void uart_idle_callback(void)
{
    /* compute how many bytes were received since last time */
    static uint32_t last_pos = 0;
    uint32_t pos = DMA_BUF_LEN - __HAL_DMA_GET_COUNTER(huart2.hdmarx); // current write index in circular DMA
    uint32_t cnt = 0;

    if (pos >= last_pos) {
        cnt = pos - last_pos;
        if (cnt) ring_write_block(&uart_dma_buf[last_pos], cnt);
    } else {
        // wrapped
        cnt = DMA_BUF_LEN - last_pos;
        if (cnt) ring_write_block(&uart_dma_buf[last_pos], cnt);
        if (pos) ring_write_block(&uart_dma_buf[0], pos);
    }
    last_pos = pos;
    // optionally restart DMA? In circular mode not necessary. If using normal mode, restart here.
}

/* Copy bytes into ring buffer (careful with concurrency). Called from IRQ context. */
static void ring_write_block(const uint8_t *data, uint32_t len)
{
    // copy as much as possible, drop if ring full
    for (uint32_t i = 0; i < len; ++i) {
        uint32_t next = (ringHead + 1) % RING_BUF_LEN;
        if (next == ringTail) {
            // ring full -> drop incoming byte (or set flag)
            // Optionally count overflow
            break;
        }
        ringBuf[ringHead] = data[i];
        ringHead = next;
    }
}

/* Peek ring buffer at offset (0 = first unread byte) */
static uint8_t ring_peek(uint32_t offset)
{
    uint32_t idx = (ringTail + offset) % RING_BUF_LEN;
    return ringBuf[idx];
}

/* Pop a byte from ring buffer (advance tail) */
static uint8_t ring_pop(void)
{
    uint8_t b = ringBuf[ringTail];
    ringTail = (ringTail + 1) % RING_BUF_LEN;
    return b;
}

void process_ring_buffer(void)
{
    // parse RTCM messages: need at least 3 bytes for header
    while (ring_available() >= 3) {
        // find sync 0xD3
        if (ring_peek(0) != 0xD3) {
            ring_pop(); // drop until sync
            continue;
        }
        // read length bits from next two bytes
        uint16_t b1 = ring_peek(1);
        uint16_t b2 = ring_peek(2);
        uint16_t payload_len = ((b1 & 0x03) << 8) | b2;
        uint16_t total_len = payload_len + 6;
        if (total_len > RTCM_MAX_LEN) {
            // invalid length: drop sync and continue
            ring_pop();
            continue;
        }
        // wait until whole packet present
        if (ring_available() < total_len) break;

        // extract packet into local buffer
        uint8_t rtcm_msg[RTCM_MAX_LEN];
        for (uint16_t i = 0; i < total_len; ++i) {
            rtcm_msg[i] = ring_pop();
        }

        // optional: verify CRC24Q here (recommended)
        // if (!crc24q_ok(rtcm_msg, total_len)) { continue; }

        // process / send via RF reliable
        static uint16_t msg_id_counter = 1;
        bool ok = send_rtcm_reliable(rtcm_msg, total_len, msg_id_counter++);
        if (!ok) {
            // handle send failure (log, retry later, store)
        }
    }
}

void process_ring_buffer_test(void)
{
	uint16_t index = 0;
	while (index < sizeof(RTCM_SAMPLE)) {
		// find sync 0xD3
		if (RTCM_SAMPLE[index] != 0xD3) {
			index++;
			continue;
		}
		// read length bits from next two bytes
		uint16_t b1 = RTCM_SAMPLE[index + 1];
		uint16_t b2 = RTCM_SAMPLE[index + 2];
		uint16_t payload_len = ((b1 & 0x03) << 8) | b2;
		uint16_t total_len = payload_len + 6;
		if (total_len > RTCM_MAX_LEN) {
			break;
		}

		// extract packet into local buffer
		uint8_t rtcm_msg[RTCM_MAX_LEN];
		for (uint16_t i = 0; i < total_len; ++i) {
			rtcm_msg[i] = RTCM_SAMPLE[index + i];
		}

		index += total_len;

		// optional: verify CRC24Q here (recommended)
		// if (!crc24q_ok(rtcm_msg, total_len)) { continue; }

		// process / send via RF reliable
		static uint16_t msg_id_counter = 1;
		bool ok = send_rtcm_reliable(rtcm_msg, total_len, msg_id_counter++);
		if (!ok) {
			// handle send failure (log, retry later, store)
		}
	}
}

bool nrf24_send_fragment(const rf_packet_t *pkt, uint8_t pkt_size)
{
    // Example pseudocode: use your driver that returns boolean
    // return nrf_driver_write(pkt, pkt_size);
    // For now we just return true to illustrate
    return (nrf24_transmit((uint8_t*)pkt, pkt_size) == 0); // implement this
}

/* send whole RTCM reliably by fragmenting */
bool send_rtcm_reliable(const uint8_t *msg, uint16_t len, uint16_t msg_id)
{
    uint8_t total = (len + FRAG_DATA_SIZE - 1) / FRAG_DATA_SIZE;
    if (total == 0) return false;

    rf_packet_t pkt;
    for (uint8_t seq = 0; seq < total; ++seq) {
        uint16_t offset = seq * FRAG_DATA_SIZE;
        uint8_t chunk = (len - offset > FRAG_DATA_SIZE) ? FRAG_DATA_SIZE : (len - offset);
        memset(&pkt, 0, sizeof(pkt));
        pkt.msg_id = msg_id;
        pkt.total = total;
        pkt.seq = seq;
        pkt.chunk_len = chunk;
        memcpy(pkt.data, &msg[offset], chunk);

        // try with retries
        bool sent = false;
        for (int r = 0; r < RF_RETRY_MAX; ++r) {
            if (nrf24_send_fragment(&pkt, sizeof(rf_packet_t))) {
                sent = true;
                break;
            }
            HAL_Delay(5 + r*3); // backoff
        }
        if (!sent) {
            // failed to send fragment -> abort message
            return false;
        }
        HAL_Delay(RF_FRAGMENT_GAP_MS);
    }
    return true;
}

void receive_rf_packet(rf_packet_t *packet)
{
  if (packet->seq == 0) {
	rx_rtcm_index = 0;
	rx_expected_total = packet->total;
	rx_received_count = 0;
  }

  memcpy(&rx_rtcm_buffer[rx_rtcm_index], packet->data, sizeof(packet->data));
  rx_rtcm_index += sizeof(packet->data);

  rx_received_count++;

  if (rx_received_count == rx_expected_total) {
#ifdef DEBUG
	printf("RTCM packet received, size=");
#endif
	// check header
	if (rx_rtcm_buffer[0] == 0xD3) {
	  uint16_t length = ((rx_rtcm_buffer[1] & 0x03) << 8) | rx_rtcm_buffer[2];

#ifdef DEBUG
	  printf("RTCM message length = ");
#endif
	  if (rx_rtcm_index >= length + 6) {
		HAL_UART_Transmit_DMA(&huart2, rx_rtcm_buffer, rx_rtcm_index);
	  }
	  else {
		printf("fail count: ");
	  }
	}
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
