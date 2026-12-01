#include <stdio.h>
#include <string.h>
#include "stm32h5xx.h"
#include "uart_drv.h"
#include "timer.h"
#include "stm32h5xx_hal.h"
#include "stm32h5xx_ll_dma.h"
#include "stm32h5xx_ll_usart.h"
#include "stm32h5xx_ll_gpio.h"
#include "serial.h"
#include "target.h"
#include "spi_drv.h"

void uart_hw_reinit_baud(uint32_t baud);

#define UART_RX_BUFFER_SIZE (8*1024)
uint8_t p_bEsp32RxRingBuffer[UART_RX_BUFFER_SIZE];
static volatile uint8_t* p_bEsp32RxHeadPtr = p_bEsp32RxRingBuffer;
static volatile uint8_t* p_bEsp32RxTailPtr = p_bEsp32RxRingBuffer;
static volatile uint32_t overrun = 0;
void esp32_rx_callback(const uint8_t* data, uint32_t len);
extern void WIFI_Dma_ResetBuffer(void);
uint8_t Init_SPI_ESP32C3 = 0;


void uart_hw_init(void)
{
    if (Init_SPI_ESP32C3 == 0)
    {
        spi_init();
        Init_SPI_ESP32C3 = 1;
    }
}

static void rxCallback(uint8_t rxChar)
{
    /* Read one byte from the receive data register */
    if (p_bEsp32RxHeadPtr != p_bEsp32RxTailPtr - 1)
    {
        if ((p_bEsp32RxHeadPtr != p_bEsp32RxRingBuffer + sizeof(p_bEsp32RxRingBuffer) - 1)
            || (p_bEsp32RxTailPtr != p_bEsp32RxRingBuffer))
        {
            *p_bEsp32RxHeadPtr++ = rxChar;
            if (p_bEsp32RxHeadPtr >= p_bEsp32RxRingBuffer + sizeof(p_bEsp32RxRingBuffer))
            {
                p_bEsp32RxHeadPtr = (volatile uint8_t*) p_bEsp32RxRingBuffer;
            }
        }
        else
        {
            overrun++;
        }
    }
    else
    {
        overrun++;
    }
}
/*
* @brief Uart data receive callback
* @param [in] data : pointer to data buffer
* @param [in] len : number of bytes received
* @retval none
*/
void esp32_rx_callback(const uint8_t* data, uint32_t len)
{
  for(uint32_t j=0;j<len;j++){
    rxCallback(*data++);
  }
}

/*
* @author Dat Le
*/
void uart_put_bytes(const uint8_t * p_src, uint32_t iLen)
{
    Send_data(p_src, iLen);
}

uint32_t uart_get_char(uint8_t * bChar)
{
    if (p_bEsp32RxHeadPtr != p_bEsp32RxTailPtr)
    {
        *bChar = *p_bEsp32RxTailPtr++;
        if (p_bEsp32RxTailPtr >= p_bEsp32RxRingBuffer + sizeof(p_bEsp32RxRingBuffer))
        {
            p_bEsp32RxTailPtr = (volatile uint8_t*) p_bEsp32RxRingBuffer;
        }
        return 1;
    }
    return 0;
}

void uart_drv_buffer_clear(void)
{
   memset(p_bEsp32RxRingBuffer, 0x00, sizeof(p_bEsp32RxRingBuffer));
   p_bEsp32RxHeadPtr = p_bEsp32RxRingBuffer;
   p_bEsp32RxTailPtr = p_bEsp32RxRingBuffer;
   overrun = 0;
//    WIFI_Dma_ResetBuffer();
}
/*
* @brief Peek the first char
*/
uint8_t uart_peek_char(uint8_t* c)
{
    if (p_bEsp32RxHeadPtr != p_bEsp32RxTailPtr)
    {
        *c = *((uint8_t*) p_bEsp32RxTailPtr);
        return 1;
    }
    return 0;
}
