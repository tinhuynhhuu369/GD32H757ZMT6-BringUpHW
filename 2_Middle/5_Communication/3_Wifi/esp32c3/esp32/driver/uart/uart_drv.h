#ifndef _UART_DRV_H
#define _UART_DRV_H
#include <stdint.h>

typedef uint32_t target_uart_t;

 //7Inch Standalone
#if (PLATFORM_STM32)
#define __UART_DMA_ENABLE__
#define UART_RX_DMA_ENABLE          1

#define UART_PERIPH                 UART4
#define UART_PERIPH_RCC_CMD         RCC_APB2PeriphClockCmd
#define UART_PERIPH_RCC             RCC_APB2Periph_USART4

#define UART_PORT_RCC               RCC_AHB1Periph_GPIOG
#define UART_PORT                   GPIOG
#define UART_PIN_RX                 GPIO_Pin_9
#define UART_PIN_TX                 GPIO_Pin_14
#define UART_TX_PIN_SOURCE          GPIO_PinSource14
#define UART_RX_PIN_SOURCE          GPIO_PinSource9
#define UART_AF_SELECT              GPIO_AF_USART6
#define UART_IRQn                   UART4_IRQn
#define UART_IRQ_HANDLER            UART4_IRQHandler

#define DMA_STREAM_TX               DMA1_Stream1
#define DMA_CHANNEL_TX              DMA_Channel_5
#define DMA_STREAM_TX_CLOCK         RCC_AHB1Periph_DMA2
#define DMA_STREAM_TX_IRQ           DMA1_Stream1_IRQn
#define DMA_STREAM_TX_TCIF          DMA_FLAG_TCIF1
#define DMA_STREAM_TX_HTCIF         DMA_FLAG_HTIF1

#define DMA_STREAM_RX               DMA1_Stream0
#define DMA_CHANNEL_RX              DMA_Channel_5
#define DMA_STREAM_RX_CLOCK         RCC_AHB1Periph_DMA2
#define DMA_STREAM_RX_IRQ           DMA1_Stream3_IRQn
#define DMA_RX_IRQ_HANDLER          DMA1_Stream3_IRQHandler
#define DMA_STREAM_RX_TCIF          DMA_FLAG_TCIF0_4
#define DMA_STREAM_RX_HTCIF         DMA_FLAG_HTIF0_4

#define ESP32_PORT_RCC              RCC_AHB1Periph_GPIOG
#define ESP32_PORT                  GPIOG
#define ESP32_PIN_RTSN              GPIO_Pin_2
#define ESP32_PIN_BOOT              GPIO_Pin_3

#elif (PLATFORM_RA)
   /* Move to "target.h" file */
#else

#define __UART_DMA_ENABLE__
#define UART_RX_DMA_ENABLE          1

#define UART_PERIPH                 USART1
#define UART_PERIPH_RCC_CMD         RCC_APB2PeriphClockCmd
#define UART_PERIPH_RCC             RCC_APB2Periph_USART1

#define UART_PORT_RCC               RCC_AHB1Periph_GPIOA
#define UART_PORT                   GPIOA
#define UART_PIN_RX                 GPIO_Pin_10
#define UART_PIN_TX                 GPIO_Pin_9
#define UART_TX_PIN_SOURCE          GPIO_PinSource9
#define UART_RX_PIN_SOURCE          GPIO_PinSource10
#define UART_AF_SELECT              GPIO_AF_USART1
#define UART_IRQn                   USART1_IRQn
#define UART_IRQ_HANDLER            USART1_IRQHandler

#define DMA_STREAM_TX               DMA2_Stream7
#define DMA_CHANNEL_TX              DMA_Channel_4
#define DMA_STREAM_TX_CLOCK         RCC_AHB1Periph_DMA2
#define DMA_STREAM_TX_IRQ           DMA1_Stream1_IRQn
#define DMA_STREAM_TX_TCIF          DMA_FLAG_TCIF7
#define DMA_STREAM_TX_HTCIF         DMA_FLAG_HTIF7

#define DMA_STREAM_RX               DMA2_Stream5
#define DMA_CHANNEL_RX              DMA_Channel_4
#define DMA_STREAM_RX_CLOCK         RCC_AHB1Periph_DMA2
#define DMA_STREAM_RX_IRQ           DMA1_Stream0_IRQn
#define DMA_RX_IRQ_HANDLER          DMA1_Stream0_IRQHandler
#define DMA_STREAM_RX_TCIF          DMA_IT_TCIF5
#define DMA_STREAM_RX_HTCIF         DMA_FLAG_HTIF5

#endif
//#define DMA_RX_BUFFER_SIZE (50)
//#define UART_RX_BUFFER_SIZE (128*4)//(2*DMA_RX_BUFFER_SIZE+64)
uint32_t uart_get_char(uint8_t * bChar);
void uart_hw_init(void);
void uart_put_bytes(const uint8_t * p_src, uint32_t iLen);
void uart_drv_buffer_clear(void);
uint8_t uart_peek_char(uint8_t* c); // Peek a char
/*
* @author Dat Le
* @date 2019-08-26
* @brief Reinit UART HW baudrate
* @param new baud rate
* @retval none
*/
void uart_hw_reinit_baud(uint32_t baud);

#endif /*_UART_DRV_H*/