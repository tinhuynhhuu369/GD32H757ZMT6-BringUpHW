#include "target.h"
#include "serial.h"
#include <string.h>

#include "stm32h5xx_hal.h"
// #include

/*=============================================================================
*
*   @section Macros
*
/=============================================================================*/
#define RX_BUF_SIZE (128 * 4)
#define DMA_RX_SIZE (128 * 3)

/*=============================================================================
*
*   @section Static functions
*
/=============================================================================*/
static void enable_dma_rx(target_uart_t uart);
static inline void dma_rx_routine(void);
static inline uint32_t swap_buffer(uint32_t cur);

/*=============================================================================
*
*   @section Static data
*
/=============================================================================*/
static LL_DMA_InitTypeDef rx_dma_conf;
static LL_DMA_InitTypeDef tx_dma_conf;
// #define BT_DMA_RX_BUFFER_0_FIXED_ADDR 0x24000000
// #define BT_DMA_RX_BUFFER_1_FIXED_ADDR BT_DMA_RX_BUFFER_0_FIXED_ADDR + RX_BUF_SIZE
// static uint8_t dma_rx_buf_0[RX_BUF_SIZE] @ BT_DMA_RX_BUFFER_0_FIXED_ADDR;
// static uint8_t dma_rx_buf_1[RX_BUF_SIZE] @ BT_DMA_RX_BUFFER_1_FIXED_ADDR;
static uint8_t dma_rx_buf_0[RX_BUF_SIZE];
static uint8_t dma_rx_buf_1[RX_BUF_SIZE];
static uart_rx_handler_t rx_handle = NULL;

int serial_init(target_uart_t uart, uint32_t baud)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;

    /*Configure GPIO pin : POWER PERIPHERAL ESP32C3 */
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    POWER_PERIPHERAL_RCC();
    GPIO_InitStruct.Pin = POWER_PERIPHERAL_PIN;
    HAL_GPIO_Init(POWER_PERIPHERAL_GPIO_Port, &GPIO_InitStruct);

    /*Configure GPIO pin : RST ESP32C3 */
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL; 
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    WIFI_BLE_RST_RCC();
    GPIO_InitStruct.Pin = WIFI_BLE_RST_PIN;
    HAL_GPIO_Init(WIFI_BLE_RST_GPIO_Port, &GPIO_InitStruct);

#if USE_ESP32C6
    uint16_t delay_ms = 100;
#else
    uint16_t delay_ms = 500;
#endif

    HAL_Delay(delay_ms);
    HAL_GPIO_WritePin(POWER_PERIPHERAL_GPIO_Port, POWER_PERIPHERAL_PIN, GPIO_PIN_RESET);
    HAL_Delay(delay_ms);
    HAL_GPIO_WritePin(WIFI_BLE_RST_GPIO_Port, WIFI_BLE_RST_PIN, GPIO_PIN_RESET);
    
    HAL_Delay(delay_ms);
    HAL_GPIO_WritePin(WIFI_BLE_RST_GPIO_Port, WIFI_BLE_RST_PIN, GPIO_PIN_SET);
    HAL_Delay(delay_ms);
    
    if (uart == (target_uart_t)(WIFI_BLE_UART_INSTANCE))
    {
        LL_GPIO_InitTypeDef GPIO_InitStruct = {0};

        /* Config GPIO for UART peripheral */
        LL_APB1_GRP1_EnableClock(WIFI_BLE_UART_TX_PORT_RCC);
        LL_APB1_GRP1_EnableClock(WIFI_BLE_UART_RX_PORT_RCC);
        GPIO_InitStruct.Mode = LL_GPIO_MODE_ALTERNATE;
        GPIO_InitStruct.Speed = LL_GPIO_SPEED_FREQ_HIGH;
        GPIO_InitStruct.Pull = LL_GPIO_OUTPUT_PUSHPULL;

        GPIO_InitStruct.Pin = WIFI_BLE_UART_TX;
        GPIO_InitStruct.Alternate = WIFI_BLE_UART_TX_PIN_AF;
        LL_GPIO_Init(WIFI_BLE_UART_TX_PORT, &GPIO_InitStruct);

        GPIO_InitStruct.Pin = WIFI_BLE_UART_RX;
        GPIO_InitStruct.Alternate = WIFI_BLE_UART_RX_PIN_AF;
        LL_GPIO_Init(WIFI_BLE_UART_RX_PORT, &GPIO_InitStruct);

        /* Config WIFI_BLE_UART peripheral */
        LL_RCC_SetUSARTClockSource(LL_RCC_USART2_CLKSOURCE_PCLK1);
        /* Peripheral clock enable */
        LL_APB1_GRP1_EnableClock(WIFI_BLE_UART_RCC);
        LL_USART_InitTypeDef uart_conf;
        USART_TypeDef* instance = (USART_TypeDef*) (uart);
        LL_USART_Disable(instance);
        LL_USART_StructInit(&uart_conf);
        uart_conf.BaudRate = baud;
        LL_USART_Init(instance, &uart_conf);
        LL_USART_SetTXFIFOThreshold(instance, LL_USART_FIFOTHRESHOLD_1_8);
        LL_USART_SetRXFIFOThreshold(instance, LL_USART_FIFOTHRESHOLD_1_8);
        LL_USART_DisableFIFO(instance);
        LL_USART_ConfigAsyncMode(instance);
        LL_USART_Enable(instance);

        /* WIFI_BLE_UART_DMA clock enable */
        LL_AHB1_GRP1_EnableClock(WIFI_BLE_UART_DMA_RCC);
        // LL_DMA_StructInit(&tx_dma_conf);
        // tx_dma_conf.Direction = LL_DMA_DIRECTION_MEMORY_TO_PERIPH;
        // tx_dma_conf.Mode = LL_DMA_MODE_NORMAL;
        // tx_dma_conf.PeriphOrM2MSrcAddress =  (uint32_t) (&instance->TDR);
        // tx_dma_conf.PeriphOrM2MSrcIncMode = LL_DMA_PERIPH_NOINCREMENT;
        // tx_dma_conf.PeriphOrM2MSrcDataSize = LL_DMA_MDATAALIGN_BYTE;
        // tx_dma_conf.MemoryOrM2MDstIncMode = LL_DMA_MEMORY_INCREMENT;
        // tx_dma_conf.MemoryOrM2MDstDataSize = LL_DMA_MDATAALIGN_BYTE;
        // tx_dma_conf.PeriphRequest = WIFI_BLE_UART_DMA_TX_REQ;
        // tx_dma_conf.Priority = LL_DMA_PRIORITY_VERYHIGH;
    } /* Support for WIFI_BLE_UART */

    return 0;
}

int serial_transmit(target_uart_t uart, const uint8_t *buf, uint32_t len)
{
    if (uart == (target_uart_t)(WIFI_BLE_UART_INSTANCE))
    {
        USART_TypeDef *instance = (USART_TypeDef *)(uart);
        for (uint32_t i = 0; i < len; i++)
        {
            /* Wait transmit buffer free */
            while (LL_USART_IsActiveFlag_TXE(instance) == 0)
                ;
            LL_USART_TransmitData8(instance, buf[i]);
        }
    }

    return 0;
}

int serial_register_dma_receive(
    target_uart_t uart,
    uart_rx_handler_t handle)
{
    if (uart == (target_uart_t)(WIFI_BLE_UART_INSTANCE))
    {
        USART_TypeDef* instance = (USART_TypeDef*) (uart);
        LL_DMA_StructInit(&rx_dma_conf);
        rx_dma_conf.Direction = LL_DMA_DIRECTION_PERIPH_TO_MEMORY;
        rx_dma_conf.Mode = LL_DMA_NORMAL;
        rx_dma_conf.SrcAddress =  (uint32_t) (&instance->RDR);
        rx_dma_conf.SrcIncMode = LL_DMA_SRC_FIXED;
        rx_dma_conf.DestIncMode = LL_DMA_DEST_INCREMENT;
        rx_dma_conf.Request = WIFI_BLE_UART_DMA_RX_REQ;
        rx_dma_conf.Priority = LL_DMA_LOW_PRIORITY_LOW_WEIGHT;

        enable_dma_rx(uart);
        rx_handle = handle;
    }

    return 0;
}

static void enable_dma_rx(target_uart_t uart)
{
    USART_TypeDef* instance = (USART_TypeDef*) (    uart);
    rx_dma_conf.DestAddress = (uint32_t) dma_rx_buf_0;
    rx_dma_conf.BlkDataLength = DMA_RX_SIZE;
    LL_DMA_Init(WIFI_BLE_UART_DMA, WIFI_BLE_UART_DMA_RX_CHANNEL, &rx_dma_conf);

    /* Configure interrupt */
    WIFI_BLE_UART_DMA_RX_IT_CLEAR(WIFI_BLE_UART_DMA, WIFI_BLE_UART_DMA_RX_CHANNEL);
    LL_DMA_EnableIT_TC(WIFI_BLE_UART_DMA, WIFI_BLE_UART_DMA_RX_CHANNEL);
    NVIC_SetPriority(WIFI_BLE_UART_RX_DMA_IRQ, 1);
    NVIC_EnableIRQ(WIFI_BLE_UART_RX_DMA_IRQ);

    LL_USART_EnableDMAReq_RX(instance);
    LL_DMA_EnableChannel(WIFI_BLE_UART_DMA, WIFI_BLE_UART_DMA_RX_CHANNEL);

    LL_USART_ClearFlag_IDLE(instance);
    LL_USART_EnableIT_IDLE(instance);
    NVIC_SetPriority(WIFI_BLE_UART_RX_IRQ, 2);
    NVIC_EnableIRQ(WIFI_BLE_UART_RX_IRQ);
} 

void WIFI_BLE_UART_RX_HANDLER(void)
{
    if (LL_USART_IsActiveFlag_IDLE(WIFI_BLE_UART_INSTANCE))
    {
        /*
         * @ref https://community.st.com/s/question/0D50X00009XkYOa/stm32f4-dma-interrupt-not-generated-all-the-time
         * @note Since STM32L4 do not generate DMA interrupts after DMA disable.
         * we need do dma routine here
         */
        LL_USART_ClearFlag_IDLE(WIFI_BLE_UART_INSTANCE);
        LL_USART_ReceiveData8(WIFI_BLE_UART_INSTANCE);
        LL_DMA_DisableChannel(WIFI_BLE_UART_DMA, WIFI_BLE_UART_DMA_RX_CHANNEL);
        dma_rx_routine();
    }
}

void WIFI_BLE_UART_RX_DMA_HANDLER(void)
{
    if (WIFI_BLE_UART_DMA_RX_IT_FLAG(WIFI_BLE_UART_DMA, WIFI_BLE_UART_DMA_RX_CHANNEL) == 1)
    {
        dma_rx_routine();
        WIFI_BLE_UART_DMA_RX_IT_CLEAR(WIFI_BLE_UART_DMA, WIFI_BLE_UART_DMA_RX_CHANNEL);
    }
}

static inline void dma_rx_routine(void)
{
    uint8_t *buf = (uint8_t *)rx_dma_conf.DestAddress;
    uint32_t len = rx_dma_conf.BlkDataLength - LL_DMA_GetBlkDataLength(WIFI_BLE_UART_DMA, WIFI_BLE_UART_DMA_RX_CHANNEL);
    rx_dma_conf.DestAddress =
        swap_buffer(rx_dma_conf.DestAddress);
    rx_dma_conf.BlkDataLength = DMA_RX_SIZE;
    WIFI_BLE_UART_DMA_RX_IT_CLEAR(WIFI_BLE_UART_DMA, WIFI_BLE_UART_DMA_RX_CHANNEL);
    LL_DMA_DisableChannel(WIFI_BLE_UART_DMA, WIFI_BLE_UART_DMA_RX_CHANNEL);
    LL_DMA_Init(WIFI_BLE_UART_DMA, WIFI_BLE_UART_DMA_RX_CHANNEL, &rx_dma_conf);
    LL_DMA_EnableChannel(WIFI_BLE_UART_DMA, WIFI_BLE_UART_DMA_RX_CHANNEL);
    if (rx_handle)
    {
        rx_handle(buf, len);
    }
}

static inline uint32_t swap_buffer(uint32_t cur)
{
    if (cur == (uint32_t)dma_rx_buf_0)
    {
        return (uint32_t)dma_rx_buf_1;
    }
    else
    {
        return (uint32_t)dma_rx_buf_0;
    }
}

int serial_change_baudrate(target_uart_t uart, uint32_t baud)
{
    USART_TypeDef *instance = (USART_TypeDef *)uart;

    /* 1. Wait until UART is idle */
    while (!LL_USART_IsActiveFlag_TC(instance));   // TX complete
    while (LL_USART_IsActiveFlag_BUSY(instance));  // H5 BUSY flag

    /* 2. Disable USART */
    LL_USART_Disable(instance);

    uint32_t prescaler  = LL_USART_GetPrescaler(instance);
    uint32_t oversample = LL_USART_GetOverSampling(instance);

    /* 3. Update BRR (LL helper does correct math) */
    LL_USART_SetBaudRate(
        instance,
        HAL_RCC_GetPCLK1Freq(),         // USART2 clock source = PCLK1
        prescaler,                      // default prescaler
        oversample,                     // default oversampling
        baud
    );

    /* 4. Re-enable USART */
    LL_USART_Enable(instance);

    return 0;
}
