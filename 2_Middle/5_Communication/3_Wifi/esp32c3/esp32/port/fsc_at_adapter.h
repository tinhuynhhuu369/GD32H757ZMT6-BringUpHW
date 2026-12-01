#ifndef fsc_at_adapter_h
#define fsc_at_adapter_h

#include <stdint.h>

/*
* @brief FSC_AT main loop
* @param none
* @reval none
*/
void fsc_at_main(void);

/*
* @brief HW intialize (serial, status pin)
* @param none
* @reval none
*/
void fsc_hw_init(void);

/*
* @brief Serial transmit
* @param [in] data : pointer to data buffer
* @param [in] len : numbers of bytes to be transmitted
* @retval 0: success, negative: error
*/
int fsc_serial_tx(const uint8_t* data, uint32_t len);

/*
* @brief milliseconds delay
* @param [in] ms: number of ms
* @retval none
*/
void fsc_at_ms_delay(uint32_t ms);

/*
* @brief Uart data receive callback
* @param [in] data : pointer to data buffer
* @param [in] len : number of bytes received
* @retval none
*/
void fsc_rx_callback(const uint8_t* data, uint32_t len);

/*
* @brief Read FSC-BT status pin
* @param none
* @retval 1 - High state, 0: low state
* @note For FSC-BT646, high state means connected, low means disconnected
*/
uint32_t status_pin_read(void);

/*
* @brief Get system tick
* @param none
* @retval Current ms tick
*/
uint32_t fsc_system_tick(void);

/*
* @brief set uart instance
*/
int fsc_set_uart_instance(uint32_t intance);



#endif /* fsc_at_adapter_h */
