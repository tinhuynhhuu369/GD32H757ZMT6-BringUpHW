#ifndef __SD_DRIVER_H__
#define __SD_DRIVER_H__

#include <stdint.h>
#include <stdbool.h>

#include "gd32h73x_75x.h"
#include "sdcard.h"

/* ---------------------------------------------------------------------------
 * microSD / TF card (slot CN1) on SDIO0, IDMA (DMA mode), 3.3 V only
 *
 *   PC8..PC11 = DAT0..DAT3, PC12 = CLK, PD2 = CMD   (sdcard.c, gpio_config)
 *   no card-detect pin: a card is "present" when it answers the init
 *   sequence (no answer = SD_CMD_RESP_TIMEOUT = SD_STATE_NO_CARD)
 *
 * Wraps the GD driver sdcard.c (Examples/SDIO/SD_readwrite):
 *   - block addressing (512 B blocks) for every card type
 *   - data goes through a 32-byte aligned bounce buffer with D-Cache
 *     maintenance, so callers may pass any buffer (USB MSC bbb_data is not
 *     32-byte aligned)
 *   - SDIO0 IRQ priority 1: above the USB IRQ (2), because the USB MSC class
 *     calls the read/write functions from the USBHS0 ISR and the DMA end is
 *     signalled by the SDIO0 ISR
 * ------------------------------------------------------------------------- */
#define SD_IRQ_PRIORITY     1U              /* SysTick 0, TIMER6 1, USBHS0 2 */

/* bus configuration: 4-bit, high speed 50 MHz (CMD6 switch, 3.3 V signalling).
   UHS-I (SDR50/104, DDR50) is not possible: no 1.8 V transceiver on the board.
   A card without high speed support falls back to default speed 25 MHz.
   If 4-bit / 50 MHz fails on the board (DAT1..3 routing, signal integrity), go back to
   SDIO_BUSMODE_1BIT and / or SD_SPEED_DEFAULT. */
#define SD_CFG_BUSMODE      SDIO_BUSMODE_4BIT
#define SD_CFG_SPEED        SD_SPEED_HIGH

#define SD_BLOCK_SIZE       512U
#define SD_BUF_BLOCKS       16U             /* bounce buffer = 8 KB = MSC_MEDIA_PACKET_SIZE */
#define SD_INIT_RETRY       5U

/* 1: run SD_SelfTest() at the end of SD_Init (blocks the boot for a moment).
   The test is non-destructive: each test area is read first and written back
   afterwards. Results in g_sd_test (Live Watch). Set to 0 once Phase 1 passes. */
#define SD_SELFTEST         1

typedef enum {
    SD_STATE_NO_CARD = 0,   /* no card answered the init (slot empty) */
    SD_STATE_READY,         /* card initialised, read/write allowed */
    SD_STATE_ERROR          /* a card answered but init failed, see g_sd_err */
} sd_state_t;

void       SD_Init(void);           /* SDIO0 IRQ + card init (card inserted before boot) */
sd_state_t SD_GetState(void);
uint32_t   SD_GetBlockCount(void);  /* number of 512 B blocks, 0 if not ready */

/* blk = block address (512 B units), n = number of blocks, any buffer alignment.
   Blocking (DMA + wait), at most ~SD_DMA_TIMEOUT_MS per 8 KB chunk.
   Not re-entrant: call from one context only (main loop OR the USB ISR). */
bool       SD_ReadBlocks(uint8_t *buf, uint32_t blk, uint32_t n);
bool       SD_WriteBlocks(const uint8_t *buf, uint32_t blk, uint32_t n);

/* debug (Live Watch) */
extern volatile sd_error_enum g_sd_err;     /* last error of the GD driver */
extern volatile uint32_t      g_sd_err_count;
extern sd_card_info_struct    g_sd_info;    /* CID / CSD / type / RCA */
extern volatile uint32_t      g_sd_clk_khz; /* SDIO_CLK after init: 50000 = high speed, 25000 = default */

#if (1 == SD_SELFTEST)
typedef struct {
    uint8_t  done;          /* 1 = test finished */
    uint8_t  passed;        /* 1 = every step passed */
    uint8_t  fail_step;     /* first failing step (1..6), 0 = none */
    uint8_t  sig_55aa;      /* 1 = block 0 ends with 0x55AA (MBR / boot sector) */
    uint32_t loops_ok;      /* step 5: passed iterations */
    uint32_t read_kBps;     /* 512 KB read through the bounce buffer, KB/s */
    uint32_t write_kBps;    /* 512 KB write, KB/s */
} sd_selftest_t;

extern volatile sd_selftest_t g_sd_test;

void SD_SelfTest(void);
#endif

#endif /* __SD_DRIVER_H__ */
