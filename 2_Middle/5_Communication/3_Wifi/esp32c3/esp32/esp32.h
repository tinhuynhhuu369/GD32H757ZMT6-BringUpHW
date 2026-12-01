#ifndef __ESP32_H
#define __ESP32_H

#include <stdint.h>
#include "esp32_ble\inc\ble.h"
#include "inc\NM.h"

#define ESP32_LIB_VERSION             "V01.05.07"
#define ESP32_WIFI_API_VERSION        "V01.01.00"
#define ESP32_BLE_API_VERSION         BLE_API_VERSION

struct esp_init {
    uint8_t* ring_buf_memory;

    /* ring buffer memory size, must be power of 2, eg. 2^a */
    uint32_t ring_buf_size;
};

/*
* @author Dat Le
* @brief ESP32 AT Main loop
*/
void ESP32_Main(void);

/*
* @author Dat Le
* @brief ESP32 Init
* @param conf pointer to esp_init struct
* @retval 0 on success, -1 on init fail ring buffer
* @note This function initializes the ESP32 AT interface, sets up the UART, and initializes the ring buffer.
*/
int ESP32_Init(struct esp_init* conf);

/*
* @author Dat Le
* @brief ESP32 get version
*/
uint8_t* ESP32_GetModuleFwVersion(void);

/*
* @author Dat Le
* @brief Select boot mode
*/
void ESP32_Bootmode(uint8_t mode);

/*
* @author Dat Le
* @author Module goes to sleep
*/
void ESP32_Sleep(uint32_t sleepTime);

/*
* @author Dat Le
* @date 2019-08-26
* @brief Change ESP32 baudrate
* @param newbaud newbaudrate
* @retval true false
*/
uint8_t ESP32_ChangeBaudRate(uint32_t newbaud);

/*
* @date Apr. 9, 2020
* @brief Status Sync. Enable internal BLE notify flag, cipmux flag.
* @author Dat le
* @param
* @retval
*/
void ESP32_Sync(void);

#endif /*__ESP32_H*/
