/* ESP32-C3 AT lib port for GD32H757: USART1 + RX ring, timer, power/reset, link stubs */
#include <stddef.h>
#include "gd32h73x_75x.h"
#include "TIMER_Tick_Driver.h"

#define ESP_UART            USART1      /* PA2 TX / PD6 RX, AF7 */
#define ESP_UART_IRQn       USART1_IRQn
#define ESP_UART_IRQ_PRIO   1U          /* above USBHS0 (2): MSC does SD I/O in the USB ISR */
#define ESP_BAUD            115200U
#define ESP_RX_SIZE         4096U       /* power of 2 */

static uint8_t           s_rx[ESP_RX_SIZE];
static volatile uint32_t s_head;
static volatile uint32_t s_tail;
static uint8_t           s_init;

/* ---------------- UART ---------------- */
void uart_hw_init(void)
{
    if(0U != s_init) { return; }

    rcu_periph_clock_enable(RCU_GPIOA);
    rcu_periph_clock_enable(RCU_GPIOD);
    rcu_periph_clock_enable(RCU_GPIOF);
    rcu_periph_clock_enable(RCU_GPIOG);
    rcu_periph_clock_enable(RCU_USART1);

    /* PF11 EN low -> PG6 low (VCC_SW on) -> 50 ms -> release EN */
    gpio_bit_reset(GPIOF, GPIO_PIN_11);
    gpio_mode_set(GPIOF, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, GPIO_PIN_11);
    gpio_output_options_set(GPIOF, GPIO_OTYPE_OD, GPIO_OSPEED_12MHZ, GPIO_PIN_11);
    gpio_bit_reset(GPIOG, GPIO_PIN_6);
    gpio_mode_set(GPIOG, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, GPIO_PIN_6);
    gpio_output_options_set(GPIOG, GPIO_OTYPE_PP, GPIO_OSPEED_12MHZ, GPIO_PIN_6);
    TMR_DelayMs(50U);
    gpio_bit_set(GPIOF, GPIO_PIN_11);

    gpio_af_set(GPIOA, GPIO_AF_7, GPIO_PIN_2);
    gpio_af_set(GPIOD, GPIO_AF_7, GPIO_PIN_6);
    gpio_mode_set(GPIOA, GPIO_MODE_AF, GPIO_PUPD_PULLUP, GPIO_PIN_2);
    gpio_output_options_set(GPIOA, GPIO_OTYPE_PP, GPIO_OSPEED_60MHZ, GPIO_PIN_2);
    gpio_mode_set(GPIOD, GPIO_MODE_AF, GPIO_PUPD_PULLUP, GPIO_PIN_6);

    usart_deinit(ESP_UART);
    usart_baudrate_set(ESP_UART, ESP_BAUD);
    usart_receive_config(ESP_UART, USART_RECEIVE_ENABLE);
    usart_transmit_config(ESP_UART, USART_TRANSMIT_ENABLE);
    usart_interrupt_enable(ESP_UART, USART_INT_RBNE);
    usart_enable(ESP_UART);

    NVIC_SetPriority(ESP_UART_IRQn, ESP_UART_IRQ_PRIO);
    NVIC_EnableIRQ(ESP_UART_IRQn);
    s_init = 1U;
}

void USART1_IRQHandler(void)            /* overrides the weak one in startup */
{
    if(RESET != usart_interrupt_flag_get(ESP_UART, USART_INT_FLAG_RBNE)) {
        uint8_t  b    = (uint8_t)usart_data_receive(ESP_UART);
        uint32_t next = (s_head + 1U) & (ESP_RX_SIZE - 1U);
        if(next != s_tail) { s_rx[s_head] = b; s_head = next; }    /* full: drop byte */
    }
    if(RESET != usart_flag_get(ESP_UART, USART_FLAG_ORERR)) {
        usart_flag_clear(ESP_UART, USART_FLAG_ORERR);
    }
}

void uart_put_bytes(const uint8_t *p_src, uint32_t len)
{
    for(uint32_t i = 0U; i < len; i++) {
        while(RESET == usart_flag_get(ESP_UART, USART_FLAG_TBE)) { }
        usart_data_transmit(ESP_UART, p_src[i]);
    }
}

uint32_t uart_get_char(uint8_t *c)
{
    if(s_head == s_tail) { return 0U; }
    *c     = s_rx[s_tail];
    s_tail = (s_tail + 1U) & (ESP_RX_SIZE - 1U);
    return 1U;
}

uint8_t uart_peek_char(uint8_t *c)
{
    if(s_head == s_tail) { return 0U; }
    *c = s_rx[s_tail];
    return 1U;
}

void uart_drv_buffer_clear(void) { s_tail = s_head; }

/* ---------------- Timer (layout must match the lib's driver/timer.h) ---------------- */
typedef struct { uint32_t totalTickMs; } timer_t;

void     Timer_Init(void)                        { }
void     System_DelayMs(uint32_t ms)             { TMR_DelayMs(ms); }
void     Timer_Create(timer_t *t, uint32_t ms)   { if(NULL != t) { t->totalTickMs = TMR_GetTick() + ms; } }
uint32_t Timer_Timeout(timer_t *t)
{
    return ((NULL == t) || ((int32_t)(TMR_GetTick() - t->totalTickMs) > 0)) ? 1U : 0U;
}

/* ---------------- Link stubs: referenced by the lib, features unused ---------------- */
uint8_t isBleModeCentral(void)      { return 0U; }
void    esp32_bootmode(uint8_t on)  { (void)on; }      /* ESP IO9 not wired to MCU */
int     WIFI__begin_default(void)   { return 0; }      /* only NM__connectDefault calls it */
void    HTTPTextOut__init(void)     { }                /* pulled in by HTTPClient.o */
