#include "target.h"
#include "serial.h"
#include <string.h>

#include "stm32h7xx_hal.h"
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
static uint8_t dma_rx_buf_0[RX_BUF_SIZE] @ ".dma_data_section";
static uint8_t dma_rx_buf_1[RX_BUF_SIZE] @ ".dma_data_section";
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
	
//	/*Configure GPIO pin : RST ESP32C3 */
//	GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
//	GPIO_InitStruct.Pull = GPIO_NOPULL; 
//	GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
//	WIFI_BLE_RST_RCC();
//	GPIO_InitStruct.Pin = WIFI_BLE_RST_PIN;
//	HAL_GPIO_Init(WIFI_BLE_RST_GPIO_Port, &GPIO_InitStruct);
	
	HAL_GPIO_WritePin(POWER_PERIPHERAL_GPIO_Port, POWER_PERIPHERAL_PIN, GPIO_PIN_SET);
	HAL_Delay(500);
	HAL_GPIO_WritePin(POWER_PERIPHERAL_GPIO_Port, POWER_PERIPHERAL_PIN, GPIO_PIN_RESET);
	HAL_Delay(500);
	
//	HAL_GPIO_WritePin(WIFI_BLE_RST_GPIO_Port, WIFI_BLE_RST_PIN, GPIO_PIN_RESET);
//	HAL_Delay(500);
//	HAL_GPIO_WritePin(WIFI_BLE_RST_GPIO_Port, WIFI_BLE_RST_PIN, GPIO_PIN_SET);
//	HAL_Delay(500);
	
    if (uart == (target_uart_t)(WIFI_BLE_UART_INSTANCE))
    {
        LL_USART_InitTypeDef uart_conf;
        LL_GPIO_InitTypeDef gpio_conf;
        USART_TypeDef* instance = (USART_TypeDef*) (uart);

        /* Config GPIO for UART peripheral */
        WIFI_BLE_UART_TX_PORT_RCC();
        WIFI_BLE_UART_RX_PORT_RCC();
        LL_GPIO_StructInit(&gpio_conf);
        gpio_conf.Mode = LL_GPIO_MODE_ALTERNATE;
        gpio_conf.Speed = LL_GPIO_SPEED_HIGH;
        gpio_conf.OutputType = LL_GPIO_OUTPUT_PUSHPULL;

        gpio_conf.Pin = WIFI_BLE_UART_TX;
        gpio_conf.Alternate = WIFI_BLE_UART_TX_PIN_AF;
        LL_GPIO_Init(WIFI_BLE_UART_TX_PORT, &gpio_conf);

        gpio_conf.Pin = WIFI_BLE_UART_RX;
        gpio_conf.Alternate = WIFI_BLE_UART_RX_PIN_AF;
        LL_GPIO_Init(WIFI_BLE_UART_RX_PORT, &gpio_conf);

        /* Config WIFI_BLE_UART peripheral */
        WIFI_BLE_UART_RCC();
        LL_USART_Disable(instance);
        LL_USART_StructInit(&uart_conf);
        uart_conf.BaudRate = baud;
        LL_USART_Init(instance, &uart_conf);
        LL_USART_Enable(instance);

        /* WIFI_BLE_UART_DMA clock enable */
        WIFI_BLE_UART_DMA_RCC();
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

int serial_transmit(target_uart_t uart, const uint8_t* buf, uint32_t len)
{
    if (uart == (target_uart_t) (WIFI_BLE_UART_INSTANCE)) {
        USART_TypeDef* instance = (USART_TypeDef*) (uart);
        for (uint32_t i = 0; i < len; i++) {
            /* Wait transmit buffer free */
            while (LL_USART_IsActiveFlag_TXE(instance) == 0);
            LL_USART_TransmitData8(instance, buf[i]);
        }
    }

    return 0;
}

int serial_register_dma_receive(
                                target_uart_t uart,
                                uart_rx_handler_t handle)
{
    if (uart == (target_uart_t) (WIFI_BLE_UART_INSTANCE)) {
        USART_TypeDef* instance = (USART_TypeDef*) (uart);
        LL_DMA_StructInit(&rx_dma_conf);
        rx_dma_conf.Direction = LL_DMA_DIRECTION_PERIPH_TO_MEMORY;
        rx_dma_conf.Mode = LL_DMA_MODE_NORMAL;
        rx_dma_conf.PeriphOrM2MSrcAddress =  (uint32_t) (&instance->RDR);
        rx_dma_conf.PeriphOrM2MSrcIncMode = LL_DMA_PERIPH_NOINCREMENT;
        rx_dma_conf.PeriphOrM2MSrcDataSize = LL_DMA_MDATAALIGN_BYTE;
        rx_dma_conf.MemoryOrM2MDstIncMode = LL_DMA_MEMORY_INCREMENT;
        rx_dma_conf.MemoryOrM2MDstDataSize = LL_DMA_PDATAALIGN_BYTE;
        rx_dma_conf.PeriphRequest = WIFI_BLE_UART_DMA_RX_REQ;
        rx_dma_conf.Priority = LL_DMA_PRIORITY_VERYHIGH;

        enable_dma_rx(uart);
        rx_handle = handle;
    }

    return 0;
}

static void enable_dma_rx(target_uart_t uart)
{
    /* SMT32LXX DMA doesn't have double buffered mode. Cirular mode is no help
    also, since it only reload registers and not able to switch buffer like
    double buffered mode.
    In order to make sure receive data correctly:
    - A DMA Half full interrupt is generated.
    - Get DMA depth and call buffer handler to process Data
    - In the mean time, switch to another buffer and enable another DMA RX
    request while stil in the ISR.
    */
    USART_TypeDef* instance = (USART_TypeDef*) (    uart);
    rx_dma_conf.MemoryOrM2MDstAddress = (uint32_t) dma_rx_buf_0;
    rx_dma_conf.NbData = DMA_RX_SIZE;
    LL_DMA_Init(WIFI_BLE_UART_DMA, WIFI_BLE_UART_DMA_RX_CHANNEL, &rx_dma_conf);

    /* Configure interrupt */
    /**
     * Fix bug fail DMA TX
     * Need DMA_EnableIT -> DMA_Clear_RX_IT
    */
    LL_DMA_EnableIT_HT(WIFI_BLE_UART_DMA, WIFI_BLE_UART_DMA_RX_CHANNEL);
    LL_DMA_EnableIT_TC(WIFI_BLE_UART_DMA, WIFI_BLE_UART_DMA_RX_CHANNEL);
    WIFI_BLE_UART_DMA_RX_IT_TC_CLEAR(WIFI_BLE_UART_DMA);
    WIFI_BLE_UART_DMA_RX_IT_HT_CLEAR(WIFI_BLE_UART_DMA);

    NVIC_SetPriority(WIFI_BLE_UART_RX_DMA_IRQ, 1);
    NVIC_ClearPendingIRQ(WIFI_BLE_UART_RX_DMA_IRQ);
    NVIC_EnableIRQ(WIFI_BLE_UART_RX_DMA_IRQ);

    LL_USART_EnableDMAReq_RX(instance);
    __DSB();
    LL_DMA_EnableStream(WIFI_BLE_UART_DMA, WIFI_BLE_UART_DMA_RX_CHANNEL);

    LL_USART_ClearFlag_IDLE(instance);
    LL_USART_EnableIT_IDLE(instance);

    NVIC_SetPriority(WIFI_BLE_UART_RX_IRQ, 2);
    NVIC_ClearPendingIRQ(WIFI_BLE_UART_RX_IRQ);
    NVIC_EnableIRQ(WIFI_BLE_UART_RX_IRQ);
}

void WIFI_BLE_UART_RX_HANDLER(void)
{
    if (LL_USART_IsActiveFlag_IDLE(WIFI_BLE_UART_INSTANCE)) {
        /*
        * @ref https://community.st.com/s/question/0D50X00009XkYOa/stm32f4-dma-interrupt-not-generated-all-the-time
        * @note Since STM32L4 do not generate DMA interrupts after DMA disable.
        * we need do dma routine here
        */
        LL_USART_ClearFlag_IDLE(WIFI_BLE_UART_INSTANCE);
        LL_USART_ReceiveData8(WIFI_BLE_UART_INSTANCE);
        LL_DMA_DisableStream(WIFI_BLE_UART_DMA, WIFI_BLE_UART_DMA_RX_CHANNEL);
        dma_rx_routine();
    }
}

void WIFI_BLE_UART_RX_DMA_HANDLER(void)
{                                   
    SCB_InvalidateDCache_by_Addr((uint32_t*)(((uint32_t)dma_rx_buf_0) & ~(uint32_t)0x1F), RX_BUF_SIZE+32);
    SCB_InvalidateDCache_by_Addr((uint32_t*)(((uint32_t)dma_rx_buf_1) & ~(uint32_t)0x1F), RX_BUF_SIZE+32);
	
    if (WIFI_BLE_UART_DMA_RX_IT_TC_FLAG(WIFI_BLE_UART_DMA) == 1
     || WIFI_BLE_UART_DMA_RX_IT_HT_FLAG(WIFI_BLE_UART_DMA) == 1
    ) {
        dma_rx_routine();
    }
}

static inline void dma_rx_routine(void)
{
    uint8_t* buf = (uint8_t*) rx_dma_conf.MemoryOrM2MDstAddress;
    uint32_t len = rx_dma_conf.NbData -
                    LL_DMA_GetDataLength(WIFI_BLE_UART_DMA, WIFI_BLE_UART_DMA_RX_CHANNEL);
    
    rx_dma_conf.MemoryOrM2MDstAddress =
        swap_buffer(rx_dma_conf.MemoryOrM2MDstAddress);
    rx_dma_conf.NbData = DMA_RX_SIZE;
    
    LL_DMA_DisableStream(WIFI_BLE_UART_DMA, WIFI_BLE_UART_DMA_RX_CHANNEL);
    WIFI_BLE_UART_DMA_RX_IT_TC_CLEAR(WIFI_BLE_UART_DMA);
    WIFI_BLE_UART_DMA_RX_IT_HT_CLEAR(WIFI_BLE_UART_DMA);

    LL_DMA_Init(WIFI_BLE_UART_DMA, WIFI_BLE_UART_DMA_RX_CHANNEL, &rx_dma_conf);
    LL_DMA_EnableStream(WIFI_BLE_UART_DMA, WIFI_BLE_UART_DMA_RX_CHANNEL);
    
    //if (!len) return;
    if (rx_handle) {
        rx_handle(buf, len);
    }
}

static inline uint32_t swap_buffer(uint32_t cur)
{
    if (cur == (uint32_t) dma_rx_buf_0) {
        return (uint32_t) dma_rx_buf_1;
    }
    else {
        return (uint32_t) dma_rx_buf_0;
    }
}