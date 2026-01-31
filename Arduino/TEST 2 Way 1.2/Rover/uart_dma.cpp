#include "uart_dma.h"

UART_HandleTypeDef* huart2;
DMA_HandleTypeDef hdma_usart2_rx;
DMA_HandleTypeDef hdma_usart2_tx;

static uint8_t rx_buffer[UART_RX_BUFFER_SIZE];
static volatile uint16_t old_pos = 0;

volatile bool uart_idle_flag = false;
volatile uint16_t uart_rx_len = 0;
static uint16_t last_size = 0; // Biến lưu vị trí cũ

extern HardwareSerial SerialLog;

void UART_DMA_Init()
{
    Serial.begin(115200);
    huart2 = Serial.getHandle();

    __HAL_UART_DISABLE_IT(huart2, UART_IT_RXNE | UART_IT_TC | UART_IT_TXE | UART_IT_PE | UART_IT_ERR);

    __HAL_RCC_USART2_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_DMA1_CLK_ENABLE();

    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = GPIO_PIN_2 | GPIO_PIN_3; // TX/RX
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF7_USART2;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    huart2->Instance = USART2;
    huart2->Init.BaudRate = 115200;
    huart2->Init.WordLength = UART_WORDLENGTH_8B;
    huart2->Init.StopBits = UART_STOPBITS_1;
    huart2->Init.Parity = UART_PARITY_NONE;
    huart2->Init.Mode = UART_MODE_TX_RX;
    huart2->Init.HwFlowCtl = UART_HWCONTROL_NONE;
    huart2->Init.OverSampling = UART_OVERSAMPLING_16;
    HAL_UART_Init(huart2);

    hdma_usart2_rx.Instance = DMA1_Stream5;
    hdma_usart2_rx.Init.Channel = DMA_CHANNEL_4;
    hdma_usart2_rx.Init.Direction = DMA_PERIPH_TO_MEMORY;
    hdma_usart2_rx.Init.PeriphInc = DMA_PINC_DISABLE;
    hdma_usart2_rx.Init.MemInc = DMA_MINC_ENABLE;
    hdma_usart2_rx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
    hdma_usart2_rx.Init.MemDataAlignment = DMA_MDATAALIGN_BYTE;
    hdma_usart2_rx.Init.Mode = DMA_CIRCULAR;
    hdma_usart2_rx.Init.Priority = DMA_PRIORITY_LOW;
    hdma_usart2_rx.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
    if (HAL_DMA_Init(&hdma_usart2_rx) != HAL_OK) {
        // Error Handler
    }   
    __HAL_LINKDMA(huart2, hdmarx, hdma_usart2_rx);

    hdma_usart2_tx.Instance = DMA1_Stream6;
    hdma_usart2_tx.Init.Channel = DMA_CHANNEL_4;
    hdma_usart2_tx.Init.Direction = DMA_MEMORY_TO_PERIPH;
    hdma_usart2_tx.Init.PeriphInc = DMA_PINC_DISABLE;
    hdma_usart2_tx.Init.MemInc = DMA_MINC_ENABLE;
    hdma_usart2_tx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
    hdma_usart2_tx.Init.MemDataAlignment = DMA_MDATAALIGN_BYTE;
    hdma_usart2_tx.Init.Mode = DMA_NORMAL;
    hdma_usart2_tx.Init.Priority = DMA_PRIORITY_LOW;
    hdma_usart2_tx.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
    if (HAL_DMA_Init(&hdma_usart2_tx) != HAL_OK) {
        // Error Handler
    }
    __HAL_LINKDMA(huart2, hdmatx, hdma_usart2_tx);
    __HAL_DMA_DISABLE_IT(&hdma_usart2_tx, DMA_IT_HT); // Tắt ngắt 50% dữ liệu, chỉ để lại ngắt 100%
    __HAL_DMA_CLEAR_FLAG(&hdma_usart2_tx, DMA_FLAG_TCIF2_6 | DMA_FLAG_HTIF2_6 | DMA_FLAG_TEIF2_6);

    // HAL_NVIC_SetPriority(DMA1_Stream6_IRQn, 5, 0); 
    // HAL_NVIC_EnableIRQ(DMA1_Stream6_IRQn);
    
    // Start DMA (IDLE mode)
    HAL_UARTEx_ReceiveToIdle_DMA(huart2, rx_buffer, UART_RX_BUFFER_SIZE);
    __HAL_DMA_DISABLE_IT(&hdma_usart2_rx, DMA_IT_HT);

}

// Đọc từ DMA circular buffer
uint16_t UART_Read(uint8_t *dest, uint16_t maxlen)
{
    uint16_t pos = UART_RX_BUFFER_SIZE - __HAL_DMA_GET_COUNTER(huart2->hdmarx);
    uint16_t len = 0;
    while (old_pos != pos && len < maxlen)
    {
        dest[len++] = rx_buffer[old_pos++];
        if (old_pos >= UART_RX_BUFFER_SIZE)
            old_pos = 0;
    }

    return len;
}

HAL_StatusTypeDef UART_Write(uint8_t *pData, uint16_t Size)
{
    if (Size == 0 || pData == NULL) return HAL_OK;

    // 1. Cưỡng ép dừng DMA nếu lượt cũ chưa xong (đề phòng kẹt)
    if (huart2->gState != HAL_UART_STATE_READY) {
        HAL_DMA_Abort(&hdma_usart2_tx);
        huart2->gState = HAL_UART_STATE_READY;
    }
    huart2->Lock = HAL_UNLOCKED;

    // 2. Xóa các cờ trạng thái của DMA để HAL không từ chối lệnh mới
    __HAL_DMA_CLEAR_FLAG(&hdma_usart2_tx, DMA_FLAG_TCIF2_6 | DMA_FLAG_HTIF2_6 | DMA_FLAG_TEIF2_6);
    
    // 3. Xóa cờ TC của UART
    __HAL_UART_CLEAR_FLAG(huart2, UART_FLAG_TC);

    // 4. Gọi hàm HAL chuẩn nhưng không dùng ngắt hoàn thành
    HAL_StatusTypeDef status = HAL_UART_Transmit_DMA(huart2, pData, Size);

    // 5. THỦ THUẬT QUAN TRỌNG: Tắt ngắt DMA ngay sau khi kích hoạt
    // Điều này ngăn không cho Handler của Arduino nhảy vào làm hỏng State
    __HAL_DMA_DISABLE_IT(&hdma_usart2_tx, DMA_IT_TC | DMA_IT_HT | DMA_IT_TE);

    return status;
}

#ifdef __cplusplus
extern "C" {
#endif

void DMA1_Stream6_IRQHandler(void) {
    HAL_DMA_IRQHandler(&hdma_usart2_tx);
}

// Ngắt cho DMA RX (Nếu bạn dùng đồng thời)
void DMA1_Stream5_IRQHandler(void) {
    HAL_DMA_IRQHandler(&hdma_usart2_rx);
}

void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size) {
    if (huart->Instance == USART2) {

        uart_rx_len = Size > last_size ? Size - last_size : (UART_RX_BUFFER_SIZE - last_size) + Size;

        last_size = Size; 
        uart_idle_flag = true;
#ifdef DEBUG
        // Đây mới là số byte thực tế của bản tin RTCM
        SerialLog.print("uart_rx_length: ");
        SerialLog.println(uart_rx_len);
#endif
        // Quan trọng: Phải gọi lại hàm mở rộng của HAL
        HAL_UARTEx_ReceiveToIdle_DMA(huart, rx_buffer, UART_RX_BUFFER_SIZE);
        __HAL_DMA_DISABLE_IT(huart->hdmarx, DMA_IT_HT);
    }
}


#ifdef __cplusplus
}
#endif
