/* ESP32-C3 (ESP-AT) app: BLE SPP request/response test + optional Wi-Fi TCP echo */
#include <string.h>
#include "esp32.h"
#include "VBUS_Inc.h"
#include "WifiClient.h"
#include "TIMER_Tick_Driver.h"
#include "ESP_App.h"

uint8_t isBLEConnected = 0U;                        /* lib reads this */

static uint8_t s_esp_ring[2048];                    /* lib internal ring, power of 2 */
static uint8_t s_tx[128];
static const uint8_t  s_dummy[] = "This is a dummy message payload 0123456789. It contains more than 20 characters.";
static const uint16_t s_pid     = 0x0312U;
#if ESP_WIFI_TEST
#define WIFI_RETRY_MS   3000U                       /* wait between join / TCP connect attempts */
#define WIFI_CHECK_MS   1000U                       /* link check period while running echo */

typedef enum { WIFI_JOIN = 0, WIFI_TCP, WIFI_RUN } wifi_state_t;

/* Live Watch: g_wifi_state, g_wifi_join_try, g_wifi_tcp_try, g_wifi_tcp_rc */
volatile wifi_state_t g_wifi_state    = WIFI_JOIN;
volatile uint32_t     g_wifi_join_try = 0U;
volatile uint32_t     g_wifi_tcp_try  = 0U;
volatile int          g_wifi_tcp_rc   = 0;

static uint8_t  s_tcp_buf[256];
static uint32_t s_wifi_next;                        /* tick of next attempt / check */

static uint8_t Tick_Reached(uint32_t t) { return ((int32_t)(TMR_GetTick() - t) >= 0) ? 1U : 0U; }

/* blocking per attempt (AT+CWJAP up to ~10 s, AT+CIPSTART a few s); BLE is paused meanwhile */
static void Wifi_Task(void)
{
    switch(g_wifi_state) {
    case WIFI_JOIN:
        if(0U == Tick_Reached(s_wifi_next)) { break; }
        g_wifi_join_try++;
        if(NM__connect(ESP_WIFI_SSID, ESP_WIFI_PASS)) {
            g_wifi_state = WIFI_TCP;
            s_wifi_next  = TMR_GetTick();           /* try TCP right away */
        } else {
            s_wifi_next  = TMR_GetTick() + WIFI_RETRY_MS;
        }
        break;

    case WIFI_TCP:
        if(0U == Tick_Reached(s_wifi_next)) { break; }
        g_wifi_tcp_try++;
        g_wifi_tcp_rc = WiFiClient__connect_host(ESP_TCP_HOST, ESP_TCP_PORT, 0U);
        if(0U != WiFiClient__is_connected()) {
            g_wifi_state = WIFI_RUN;
            s_wifi_next  = TMR_GetTick() + WIFI_CHECK_MS;
        } else if(!NM__is_connected()) {
            g_wifi_state = WIFI_JOIN;               /* AP lost: rejoin first */
            s_wifi_next  = TMR_GetTick() + WIFI_RETRY_MS;
        } else {
            s_wifi_next  = TMR_GetTick() + WIFI_RETRY_MS;
        }
        break;

    case WIFI_RUN:
    default:
        {
            int n = WiFiClient__receive((char *)s_tcp_buf, sizeof(s_tcp_buf));
            if(n > 0) { (void)WiFiClient__send_all((const char *)s_tcp_buf, n); }    /* echo */
        }
        if(0U != Tick_Reached(s_wifi_next)) {
            s_wifi_next = TMR_GetTick() + WIFI_CHECK_MS;
            if(0U == WiFiClient__is_connected()) {  /* server closed / link dropped */
                WiFiClient__close();
                g_wifi_state = WIFI_TCP;
                s_wifi_next  = TMR_GetTick() + WIFI_RETRY_MS;
            }
        }
        break;
    }
}
#endif

static void Port_Connected(uint8_t status)
{
    isBLEConnected = status;
    if(0U != status) {
        TMR_DelayMs(500U);
        (void)BLE_EnableSPPMode();
    }
}

static void ProcessCmd(void *cmd)
{
    const VBUS_MSG *msg = (const VBUS_MSG *)cmd;
    uint16_t len;

    if(0x99U == msg->MsgID)      { len = sizeof(s_dummy); memcpy(s_tx, s_dummy, len); }
    else if(0xE7U == msg->MsgID) { len = sizeof(s_pid);   memcpy(s_tx, &s_pid, len); }
    else                         { len = 2U; s_tx[0] = 0xC1U; s_tx[1] = 0x00U; }    /* ACK */

    (void)BLE_SendMsgBuffer(msg->MsgID, len, s_tx);
}

void ESP_App_Init(void)
{
    struct esp_init conf = { s_esp_ring, sizeof(s_esp_ring) };
    (void)ESP32_Init(&conf);                        /* -> uart_hw_init: PG6 LOW, EN pulse */
    BLE_RegisterConnectedCallback(Port_Connected);
    BLE_RegisterCommandCallBack(ProcessCmd);
    (void)BLE_Startup();

#if ESP_WIFI_TEST
    g_wifi_state = WIFI_JOIN;                       /* Wi-Fi join/connect is retried in ESP_App_Task */
    s_wifi_next  = TMR_GetTick();
#endif
}

void ESP_App_Task(void)
{
    ESP32_Main();                                   /* rx + async + BLE_main -> ProcessCmd */
#if ESP_WIFI_TEST
    Wifi_Task();
#endif
}
