/*
* @copyright Innova Electronics Vietnam
* @brief Serial communication API
* @file serial.h
*/

/*
* @details Sep. 25, 2020 - Initial
*/

#ifndef serial_h
#define serial_h

#include <stdint.h>
#include "target.h" /* Contains UART peripheral profile */


/*
* @brief
*/
typedef void (*uart_rx_handler_t) (const uint8_t*, uint32_t );

/*
* @fn serial_init
* @brief Init serial module
* @param [in] uart : uart peripheral according to target.h
* @param [in] baud : desired baudrate
* @retval 0: success, negative: error
*/
int serial_init(target_uart_t uart, uint32_t baud);

/*
* @fn serial_transmit
* @brief Transmit data byte bye byte
* @param [in] uart : uart peripheral according to target.h
* @param [in] buf : buffer stores data need to be transmitted
* @param [in] len : len of data buffer
* @retval 0: success, negative: error
*/
int serial_transmit(target_uart_t uart, const uint8_t* buf, uint32_t len);

/*
* @fn serial_transmit_dma_sync
* @brief Transmit data using DMA, blocking mode
* @note This API will block if another DMA is processing
* @param [in] uart : uart peripheral according to target.h
* @param [in] buf : buffer stores data need to be transmitted
* @param [in] len : len of data buffer
* @retval 0: success, negative: error
*/
int serial_transmit_dma_sync(
							target_uart_t uart,
							const uint8_t* buf,
							uint32_t len);

/*
* @fn serial_receive
* @brief Receive byte bye byte with timeout
* @param [in] uart : uart peripheral according to target.h
* @param [out] buf : buffer stores data need to be transmitted
* @param [in] len : len of data need to be received
* @param [in] timeout : timeout in millis
* @note if timeout is 0, the API will blocks until <len> is received.
* @note if dma receive is working, it will return immediately with no data
* @retval number of byte received
*/
uint32_t serial_receive(
						target_uart_t uart,
					 	uint8_t* buf,
					 	uint32_t len,
					 	uint32_t timeout);

/*
* @fn serial_register_dma_receive
* @brief Register handle for DMA receive
* @param [in] uart : uart peripheral according to target.h
* @param [in] uart_rx_handler_t : callback for received data
* @retval 0: success, negative: error
*/
int serial_register_dma_receive(target_uart_t uart,uart_rx_handler_t handle);

int serial_change_baudrate(target_uart_t uart, uint32_t baud);

#endif /*serial_h*/