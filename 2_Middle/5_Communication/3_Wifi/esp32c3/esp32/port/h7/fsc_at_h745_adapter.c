#include "fsc_at_adapter.h"
#include "target.h"
#include "serial.h"
#include "ble.h"

#include "stm32h7xx.h"
#include "stm32h7xx_ll_gpio.h"

/*=============================================================================
*
*   @section Private functions
*
/=============================================================================*/

/*
* @brief FSC_AT main loop
* @param none
* @reval none
*/
void fsc_at_main(void)
{
    /* Call this one or just BLE_main(); */
    BLE_main();
}

/*
* @brief HW intialize (serial, status pin)
* @param none
* @reval none
*/
void fsc_hw_init(void)
{
    serial_init(WIFI_BLE_UART, 115200);
    // serial_register_dma_receive(WIFI_BLE_UART, fsc_rx_callback);
}

/*
* @brief milliseconds delay
* @param [in] ms: number of ms
* @retval none
*/
void fsc_at_ms_delay(uint32_t ms)
{
    HAL_Delay(ms);
}

/*
* @brief Serial transmit
* @param [in] data : pointer to data buffer
* @param [in] len : numbers of bytes to be transmitted
* @retval 0: success, negative: error
*/
int fsc_serial_tx(const uint8_t* data, uint32_t len)
{
    return serial_transmit(WIFI_BLE_UART, data, len);
}

/*
* @brief Get system tick
* @param none
* @retval Current ms tick
*/
uint32_t fsc_system_tick(void)
{
    return HAL_GetTick();
}

