#include <stdint.h>

#if (STM32H563XX)
    #define ESP32C3_UART_H5    1
#elif (STM32H5E5XX)
    //#define ESP32C6_UART_H5    1
    #define ESP32C3_UART_H5    1
#elif (STM32H745XX)
    #define ESP32C3_UART_H7    1
#elif (PLATFORM_RA)
    #define ESP32C3_UART_RA    1
#endif

#if ESP32C3_UART_H7
#include "stm32h7xx.h"
#include "stm32h7xx_ll_gpio.h"
#include "stm32h7xx_ll_usart.h"
#include "stm32h7xx_ll_dma.h"
#include "stm32h7xx_ll_rcc.h"
#include "stm32h7xx_ll_bus.h"

#elif ESP32C3_UART_H5
#include "stm32h5xx.h"
#include "stm32h5xx_ll_gpio.h"
#include "stm32h5xx_ll_usart.h"
#include "stm32h5xx_ll_dma.h"
#include "stm32h5xx_ll_rcc.h"
#include "stm32h5xx_ll_bus.h"

#elif ESP32C3_UART_RA

#endif


void WIFI_BLE_UART_RX_DMA_HANDLER(void);
void WIFI_BLE_UART_RX_HANDLER(void);
typedef uint32_t target_uart_t;

#ifdef ESP32C3_UART_RA
    #define WIFI_BLE_UART                               ((target_uart_t) UART5)
#else
    #define WIFI_BLE_UART                               ((target_uart_t) USART2)
#endif

/*=============================================================================
*
*   @section Wifi Bluetooth UART ESP32C3
*
/=============================================================================*/
#if ESP32C3_UART_H7
#define WIFI_BLE_UART_INSTANCE                      (USART2)

#define WIFI_BLE_UART_RCC                           __HAL_RCC_USART2_CLK_ENABLE
#define WIFI_BLE_UART_TX_PORT                       (GPIOA)
#define WIFI_BLE_UART_RX_PORT                       (GPIOD)
#define WIFI_BLE_UART_TX                            (LL_GPIO_PIN_2)
#define WIFI_BLE_UART_RX                            (LL_GPIO_PIN_6)

#define WIFI_BLE_UART_TX_PIN_AF                      (LL_GPIO_AF_7)
#define WIFI_BLE_UART_RX_PIN_AF                      (LL_GPIO_AF_7)
#define WIFI_BLE_UART_TX_PORT_RCC                    __HAL_RCC_GPIOA_CLK_ENABLE
#define WIFI_BLE_UART_RX_PORT_RCC                    __HAL_RCC_GPIOD_CLK_ENABLE

/*
* UART DMA
* @note Config DMA TX & RX
* USART2 uses DMA1 chanel 0 for TX
* and channel 1 for RX
*/
#define WIFI_BLE_UART_DMA                         (DMA1)
#define WIFI_BLE_UART_DMA_RCC                     __HAL_RCC_DMA1_CLK_ENABLE
// #define WIFI_BLE_UART_DMA_TX_REQ                  LL_DMAMUX1_REQ_USART2_TX
#define WIFI_BLE_UART_DMA_RX_REQ                  LL_DMAMUX1_REQ_USART2_RX

// #define WIFI_BLE_UART_DMA_TX_CHANNEL              (LL_DMA_STREAM_0)
// #define WIFI_BLE_UART_DMA_TX_TC_IS_SET            LL_DMA_IsActiveFlag_TC0
// #define WIFI_BLE_UART_DMA_TX_IT_CLEAR             LL_DMA_ClearFlag_TC0

#define WIFI_BLE_UART_DMA_RX_CHANNEL              (LL_DMA_STREAM_1)
#define WIFI_BLE_UART_DMA_RX_IT_TC_FLAG           LL_DMA_IsActiveFlag_TC1
#define WIFI_BLE_UART_DMA_RX_IT_HT_FLAG           LL_DMA_IsActiveFlag_HT1
#define WIFI_BLE_UART_DMA_RX_IT_TC_CLEAR          LL_DMA_ClearFlag_TC1
#define WIFI_BLE_UART_DMA_RX_IT_HT_CLEAR          LL_DMA_ClearFlag_HT1

#define WIFI_BLE_UART_RX_HANDLER                  USART2_IRQHandler
#define WIFI_BLE_UART_RX_IRQ                      USART2_IRQn
#define WIFI_BLE_UART_RX_DMA_HANDLER              DMA1_Stream1_IRQHandler
#define WIFI_BLE_UART_RX_DMA_IRQ                  DMA1_Stream1_IRQn

#define POWER_PERIPHERAL_RCC                        __HAL_RCC_GPIOD_CLK_ENABLE
#define POWER_PERIPHERAL_GPIO_Port                  GPIOD
#define POWER_PERIPHERAL_PIN                        GPIO_PIN_3

#define WIFI_BLE_RST_RCC                            __HAL_RCC_GPIOA_CLK_ENABLE
#define WIFI_BLE_RST_GPIO_Port                      GPIOA
#define WIFI_BLE_RST_PIN                            GPIO_PIN_15

#elif (ESP32C3_UART_H5)
#define WIFI_BLE_UART_INSTANCE                      (USART2)

#define WIFI_BLE_UART_RCC                           LL_APB1_GRP1_PERIPH_USART2
#define WIFI_BLE_UART_TX_PORT                       (GPIOA)
#define WIFI_BLE_UART_RX_PORT                       (GPIOD)
#define WIFI_BLE_UART_TX                            (LL_GPIO_PIN_2)
#define WIFI_BLE_UART_RX                            (LL_GPIO_PIN_6)

#define WIFI_BLE_UART_TX_PIN_AF                      (LL_GPIO_AF_7)
#define WIFI_BLE_UART_RX_PIN_AF                      (LL_GPIO_AF_7)
#define WIFI_BLE_UART_TX_PORT_RCC                    LL_AHB2_GRP1_PERIPH_GPIOA
#define WIFI_BLE_UART_RX_PORT_RCC                    LL_AHB2_GRP1_PERIPH_GPIOD

/*
* UART DMA
* @note Config DMA TX & RX
* USART2 uses DMA1 chanel 0 for TX
* and channel 1 for RX
*/
#define WIFI_BLE_UART_DMA                         (GPDMA1)
#define WIFI_BLE_UART_DMA_RCC                     LL_AHB1_GRP1_PERIPH_GPDMA1
// #define WIFI_BLE_UART_DMA_TX_REQ                  LL_DMAMUX1_REQ_USART2_TX
#define WIFI_BLE_UART_DMA_RX_REQ                  GPDMA1_REQUEST_USART2_RX

// #define WIFI_BLE_UART_DMA_TX_CHANNEL              (LL_DMA_STREAM_0)
// #define WIFI_BLE_UART_DMA_TX_TC_IS_SET            LL_DMA_IsActiveFlag_TC0
// #define WIFI_BLE_UART_DMA_TX_IT_CLEAR             LL_DMA_ClearFlag_TC0

#define WIFI_BLE_UART_DMA_RX_CHANNEL              (LL_DMA_CHANNEL_1)
#define WIFI_BLE_UART_DMA_RX_IT_FLAG              LL_DMA_IsActiveFlag_TC
#define WIFI_BLE_UART_DMA_RX_IT_CLEAR             LL_DMA_ClearFlag_TC

#define WIFI_BLE_UART_RX_HANDLER                  USART2_IRQHandler
#define WIFI_BLE_UART_RX_IRQ                      USART2_IRQn
#define WIFI_BLE_UART_RX_DMA_HANDLER              GPDMA1_Channel1_IRQHandler
#define WIFI_BLE_UART_RX_DMA_IRQ                  GPDMA1_Channel1_IRQn

#if (HW_SDS43B_REVF_H5)
#define POWER_PERIPHERAL_RCC                        __HAL_RCC_GPIOE_CLK_ENABLE
#define POWER_PERIPHERAL_GPIO_Port                  GPIOE
#define POWER_PERIPHERAL_PIN                        GPIO_PIN_3

#define WIFI_BLE_RST_RCC                            __HAL_RCC_GPIOG_CLK_ENABLE
#define WIFI_BLE_RST_GPIO_Port                      GPIOG
#define WIFI_BLE_RST_PIN                            GPIO_PIN_2
#else
#define POWER_PERIPHERAL_RCC                        __HAL_RCC_GPIOG_CLK_ENABLE
#define POWER_PERIPHERAL_GPIO_Port                  GPIOG
#define POWER_PERIPHERAL_PIN                        GPIO_PIN_6

#define WIFI_BLE_RST_RCC                            __HAL_RCC_GPIOF_CLK_ENABLE
#define WIFI_BLE_RST_GPIO_Port                      GPIOF
#define WIFI_BLE_RST_PIN                            GPIO_PIN_11
#endif

#elif (ESP32C3_UART_RA)
    #if (USE_FEASCOM_BT)
    
        #define UART5                       5
        
        #define BT_UART                     ((target_uart_t)UART5)
        #define BT_UART_INSTANCE            UART5
        
        #define BT_UART_PORT                (0x05)
        #define BT_UART_TX_PIN              (0x01)
        #define BT_UART_RX_PIN              (0x02)
        #define BT_UART_PIN_AF              ((uint32_t)IOPORT_CFG_PERIPHERAL_PIN | (uint32_t)(IOPORT_PERIPHERAL_SCI1_3_5_7_9))
        
        #define BT_STATUS_PORT              (0x05)
        #define BT_STATUS_PIN               (0x04)
        #define BT_STATUS_PIN_AF            ((uint32_t)IOPORT_CFG_PORT_DIRECTION_INPUT | (uint32_t)IOPORT_CFG_PULLUP_ENABLE)
        
        #define BT_RSTN_PORT                (0x05)
        #define BT_RSTN_PIN                 (0x03)
        #define BT_RSTN_PIN_AF              ((uint32_t)IOPORT_CFG_PORT_DIRECTION_OUTPUT | (uint32_t)IOPORT_CFG_PORT_OUTPUT_HIGH)
    #else
        #define UART5                       5
        
        #define BT_UART                     ((target_uart_t)UART5)
        #define BT_UART_INSTANCE            UART5
        
        #define BT_UART_PORT                (0x05)
        #define BT_UART_TX_PIN              (0x02)
        #define BT_UART_RX_PIN              (0x01)
        #define BT_UART_PIN_AF              ((uint32_t)IOPORT_CFG_PERIPHERAL_PIN | (uint32_t)(IOPORT_PERIPHERAL_SCI1_3_5_7_9))
        
        // #define BT_STATUS_PORT              (0x05)
        // #define BT_STATUS_PIN               (0x04)
        // #define BT_STATUS_PIN_AF            ((uint32_t)IOPORT_CFG_PORT_DIRECTION_INPUT | (uint32_t)IOPORT_CFG_PULLUP_ENABLE)
        
        #define BT_RSTN_PORT                (0x05)
        #define BT_RSTN_PIN                 (0x04)
        #define BT_RSTN_PIN_AF              ((uint32_t)IOPORT_CFG_PORT_DIRECTION_OUTPUT | (uint32_t)IOPORT_CFG_PORT_OUTPUT_HIGH)

        #define PERIPHERALS_PWR_PORT                (0x0A)
        #define PERIPHERALS_PWR_PIN                 (0x09)
        #define PERIPHERALS_PWR_PIN_AF              ((uint32_t)IOPORT_CFG_PORT_DIRECTION_OUTPUT | (uint32_t)IOPORT_CFG_PORT_OUTPUT_HIGH)
    #endif
#else // ESP32C3 SPI

#define WIFI_BLE_SPI                                (SPI1)

#define WIFI_BLE_SPI_RCC                            __HAL_RCC_SPI1_CLK_ENABLE
#define WIFI_BLE_SPI_PORT                           GPIOA
#define WIFI_BLE_SPI_PORT_CLK                       GPIOB
#define WIFI_BLE_SPI_PORT_CS                        GPIOG
#define WIFI_BLE_SPI_MISO                           GPIO_PIN_6
#define WIFI_BLE_SPI_MOSI                           GPIO_PIN_7
#define WIFI_BLE_SPI_CLK                            GPIO_PIN_3
#define WIFI_BLE_SPI_CS                             GPIO_PIN_3

#define WIFI_BLE_SPI_PIN_AF                         GPIO_AF5_SPI1
#define WIFI_BLE_SPI_PORT_RCC                       __HAL_RCC_GPIOA_CLK_ENABLE
#define WIFI_BLE_SPI_PORT_CLK_RCC                   __HAL_RCC_GPIOB_CLK_ENABLE
#define WIFI_BLE_SPI_PORT_CS_RCC                    __HAL_RCC_GPIOG_CLK_ENABLE

#define WIFI_BLE_SPI_HANDSHAKE_PORT                 GPIOD
#define WIFI_BLE_SPI_HANDSHAKE                      GPIO_PIN_12
#define WIFI_BLE_SPI_HANDSHAKE_PORT_RCC             __HAL_RCC_GPIOD_CLK_ENABLE
#define WIFI_BLE_SPI_HANDSHAKE_HANDLER              EXTI12_IRQHandler
#define WIFI_BLE_SPI_HANDSHAKE_IRQ                  EXTI12_IRQn

#define POWER_PERIPHERAL_RCC                        __HAL_RCC_GPIOG_CLK_ENABLE
#define POWER_PERIPHERAL_GPIO_Port                  GPIOG
#define POWER_PERIPHERAL_PIN                        GPIO_PIN_6

#define WIFI_BLE_RST_RCC                            __HAL_RCC_GPIOF_CLK_ENABLE
#define WIFI_BLE_RST_GPIO_Port                      GPIOF
#define WIFI_BLE_RST_PIN                            GPIO_PIN_11
#endif