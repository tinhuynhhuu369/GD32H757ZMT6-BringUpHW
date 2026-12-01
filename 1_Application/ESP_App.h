#ifndef ESP_APP_H
#define ESP_APP_H

/* 1: after BLE start, join Wi-Fi and run a TCP echo test (needs the 4 defines below) */
#define ESP_WIFI_TEST       1
#define ESP_WIFI_SSID       "InnovaTester"         /* placeholder: do not commit real credentials */
#define ESP_WIFI_PASS       "Inn0v@VN"
#define ESP_TCP_HOST        "172.16.40.191"     /* PC running Tools/esp_test.py tcp */
#define ESP_TCP_PORT        5000U

/* blocking ~1-2 s (AT sync); TMR_Init must have run */
void ESP_App_Init(void);
/* non-blocking, call from the main loop */
void ESP_App_Task(void);

#endif /* ESP_APP_H */
