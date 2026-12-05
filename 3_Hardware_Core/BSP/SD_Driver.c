/*!
    \file    SD_Driver.c
    \brief   microSD / TF card on SDIO0, DMA mode, on top of the GD driver sdcard.c
*/

#include "SD_Driver.h"
#include "TIMER_Tick_Driver.h"
#include <string.h>

volatile sd_error_enum g_sd_err = SD_OK;
volatile uint32_t      g_sd_err_count = 0U;
sd_card_info_struct    g_sd_info;
volatile uint32_t      g_sd_clk_khz = 0U;

static sd_state_t s_state = SD_STATE_NO_CARD;
static uint32_t   s_block_count = 0U;

/* IDMA buffer: 32-byte aligned (D-Cache line) and a multiple of 32 bytes, so the
   cache maintenance below never touches a neighbouring variable.
   In AXI SRAM (0x24000000, default RW placement): reachable by the SDIO IDMA. */
#pragma data_alignment=32
static uint8_t s_dma_buf[SD_BUF_BLOCKS * SD_BLOCK_SIZE];

/* card init sequence of the GD example (SD_readwrite main.c, sd_io_init) */
static sd_error_enum card_init(void)
{
    sd_error_enum status;
    uint32_t cardstate = 0U;

    status = sd_init();
    if(SD_OK == status) {
        status = sd_card_information_get(&g_sd_info);
    }
    if(SD_OK == status) {
        status = sd_card_select_deselect(g_sd_info.card_rca);
    }
    if(SD_OK == status) {
        status = sd_cardstatus_get(&cardstate);
    }
    /* card locked by a password: try to unlock it (as the GD example does) */
    if((SD_OK == status) && (0U != (cardstate & 0x02000000U))) {
        status = sd_lock_unlock(SD_UNLOCK);
    }
    if(SD_OK == status) {
        status = sd_bus_mode_config(SD_CFG_BUSMODE, SD_CFG_SPEED);
    }
    if(SD_OK == status) {
        status = sd_transfer_mode_config(SD_DMA_MODE);
    }
    return status;
}

static void record_error(sd_error_enum err)
{
    g_sd_err = err;
    g_sd_err_count++;
}

void SD_Init(void)
{
    uint32_t i;
    sd_error_enum status = SD_ERROR;

    /* SDIO0 IRQ (DMA end / data errors), above USBHS0 */
    NVIC_SetPriority(SDIO0_IRQn, SD_IRQ_PRIORITY);
    NVIC_EnableIRQ(SDIO0_IRQn);

    s_state = SD_STATE_NO_CARD;
    s_block_count = 0U;

    /* no card-detect pin: always try the card, the answer tells if one is there */
    for(i = 0U; i < SD_INIT_RETRY; i++) {
        status = card_init();
        if((SD_OK == status) || (SD_CMD_RESP_TIMEOUT == status)) {
            break;      /* OK, or no card answering: retrying does not help */
        }
    }

    if(SD_OK == status) {
        /* sd_card_capacity_get() is in KB -> 2 blocks of 512 B per KB */
        s_block_count = sd_card_capacity_get() * 2U;
        g_sd_clk_khz = sd_bus_clock_khz_get();
        s_state = SD_STATE_READY;
    } else if(SD_CMD_RESP_TIMEOUT == status) {
        /* no response to CMD8/CMD55/ACMD41/CMD2...: slot empty (or card dead) */
        g_sd_err = status;
        s_state = SD_STATE_NO_CARD;
    } else {
        record_error(status);
        s_state = SD_STATE_ERROR;
    }

#if (1 == SD_SELFTEST)
    if(SD_STATE_READY == s_state) {
        SD_SelfTest();
    }
#endif
}

sd_state_t SD_GetState(void)
{
    return s_state;
}

uint32_t SD_GetBlockCount(void)
{
    return (SD_STATE_READY == s_state) ? s_block_count : 0U;
}

static bool range_ok(const uint8_t *buf, uint32_t blk, uint32_t n)
{
    return (SD_STATE_READY == s_state) && (NULL != buf) && (0U != n) &&
           (blk < s_block_count) && (n <= (s_block_count - blk));
}

bool SD_ReadBlocks(uint8_t *buf, uint32_t blk, uint32_t n)
{
    sd_error_enum status;
    uint32_t cnt, len;

    if(!range_ok(buf, blk, n)) {
        return false;
    }

    while(n > 0U) {
        cnt = (n > SD_BUF_BLOCKS) ? SD_BUF_BLOCKS : n;
        len = cnt * SD_BLOCK_SIZE;

        /* drop any cached copy before the IDMA writes the RAM */
        SCB_InvalidateDCache_by_Addr(s_dma_buf, (int32_t)len);

        if(1U == cnt) {
            status = sd_block_read((uint32_t *)s_dma_buf, blk, SD_BLOCK_SIZE);
        } else {
            status = sd_multiblocks_read((uint32_t *)s_dma_buf, blk, SD_BLOCK_SIZE, cnt);
        }
        if(SD_OK != status) {
            record_error(status);
            return false;
        }

        /* again after the transfer: lines speculatively refilled during the DMA */
        SCB_InvalidateDCache_by_Addr(s_dma_buf, (int32_t)len);
        memcpy(buf, s_dma_buf, len);

        buf += len;
        blk += cnt;
        n   -= cnt;
    }
    return true;
}

bool SD_WriteBlocks(const uint8_t *buf, uint32_t blk, uint32_t n)
{
    sd_error_enum status;
    uint32_t cnt, len;

    if(!range_ok(buf, blk, n)) {
        return false;
    }

    while(n > 0U) {
        cnt = (n > SD_BUF_BLOCKS) ? SD_BUF_BLOCKS : n;
        len = cnt * SD_BLOCK_SIZE;

        memcpy(s_dma_buf, buf, len);
        /* push the data from the D-Cache to RAM before the IDMA reads it */
        SCB_CleanDCache_by_Addr(s_dma_buf, (int32_t)len);

        if(1U == cnt) {
            status = sd_block_write((uint32_t *)s_dma_buf, blk, SD_BLOCK_SIZE);
        } else {
            status = sd_multiblocks_write((uint32_t *)s_dma_buf, blk, SD_BLOCK_SIZE, cnt);
        }
        if(SD_OK != status) {
            record_error(status);
            return false;
        }

        buf += len;
        blk += cnt;
        n   -= cnt;
    }
    return true;
}

/* ---- Phase 1 self-test ---------------------------------------------------- */
#if (1 == SD_SELFTEST)

#define TEST_MAX_BLOCKS     20U     /* 16 + 4: also exercises the 8 KB chunking */
#define TEST_LEN            (TEST_MAX_BLOCKS * SD_BLOCK_SIZE)
#define TEST_LOOPS          50U     /* step 5: repeated 8 KB round trips (cache) */
#define SPEED_CHUNKS        64U     /* step 6: 64 x 8 KB = 512 KB */

volatile sd_selftest_t g_sd_test;

static uint8_t s_backup[TEST_LEN];
static uint8_t s_pat[TEST_LEN + 4U];
static uint8_t s_chk[TEST_LEN + 4U];

/* write a pattern, read it back, compare. Buffers deliberately NOT 32-byte
   aligned (as the USB MSC buffer), so the bounce buffer path is the one tested */
static bool roundtrip(uint32_t blk, uint32_t n, uint32_t seed)
{
    uint8_t *pat = &s_pat[1];
    uint8_t *chk = &s_chk[3];
    uint32_t len = n * SD_BLOCK_SIZE;
    uint32_t i;

    for(i = 0U; i < len; i++) {
        pat[i] = (uint8_t)(seed + (i * 7U) + (i >> 9));
    }
    if(!SD_WriteBlocks(pat, blk, n)) {
        return false;
    }
    memset(chk, 0, len);
    if(!SD_ReadBlocks(chk, blk, n)) {
        return false;
    }
    return (0 == memcmp(pat, chk, len));
}

/* back up the area, run `loops` round trips, restore the area */
static bool test_area(uint32_t blk, uint32_t n, uint32_t seed, uint32_t loops, volatile uint32_t *loops_ok)
{
    bool ok = true;
    uint32_t i;

    if(!SD_ReadBlocks(s_backup, blk, n)) {
        return false;
    }
    for(i = 0U; i < loops; i++) {
        if(!roundtrip(blk, n, seed + i)) {
            ok = false;
            break;
        }
        if(NULL != loops_ok) {
            (*loops_ok)++;
        }
    }
    if(!SD_WriteBlocks(s_backup, blk, n)) {
        ok = false;
    }
    return ok;
}

static uint32_t kbps(uint32_t kbytes, uint32_t ms)
{
    return (kbytes * 1000U) / ((0U != ms) ? ms : 1U);
}

/* step 6: 512 KB read and write through SD_ReadBlocks / SD_WriteBlocks */
static bool test_speed(uint32_t blk)
{
    bool ok = true;
    uint32_t i, start;

    if(!SD_ReadBlocks(s_backup, blk, SD_BUF_BLOCKS)) {
        return false;
    }

    start = TMR_GetTick();
    for(i = 0U; (i < SPEED_CHUNKS) && ok; i++) {
        ok = SD_ReadBlocks(s_chk, blk, SD_BUF_BLOCKS);
    }
    g_sd_test.read_kBps = kbps(SPEED_CHUNKS * 8U, TMR_GetTick() - start);

    start = TMR_GetTick();
    for(i = 0U; (i < SPEED_CHUNKS) && ok; i++) {
        ok = SD_WriteBlocks(s_pat, blk, SD_BUF_BLOCKS);
    }
    g_sd_test.write_kBps = kbps(SPEED_CHUNKS * 8U, TMR_GetTick() - start);

    if(!SD_WriteBlocks(s_backup, blk, SD_BUF_BLOCKS)) {
        ok = false;
    }
    return ok;
}

void SD_SelfTest(void)
{
    uint8_t step = 0U;
    bool ok;

    memset((void *)&g_sd_test, 0, sizeof(g_sd_test));

    /* step 1: block 0, MBR / boot sector signature (info only, an unformatted
       card has none) */
    step = 1U;
    ok = SD_ReadBlocks(s_chk, 0U, 1U);
    if(ok) {
        g_sd_test.sig_55aa = ((0x55U == s_chk[510]) && (0xAAU == s_chk[511])) ? 1U : 0U;

        /* test areas: blocks 100..2020, before the first partition of a card
           formatted with the default alignment (4 MB = block 8192) and restored
           after the test anyway */

        /* step 2: single block (CMD17 / CMD24) */
        step = 2U;
        ok = test_area(100U, 1U, 0x11U, 1U, NULL);
    }
    if(ok) {
        /* step 3: 3 blocks (CMD18 / CMD25), as the GD example */
        step = 3U;
        ok = test_area(200U, 3U, 0x22U, 1U, NULL);
    }
    if(ok) {
        /* step 4: 20 blocks -> 16 + 4 through the bounce buffer */
        step = 4U;
        ok = test_area(2000U, TEST_MAX_BLOCKS, 0x33U, 1U, NULL);
    }
    if(ok) {
        /* step 5: 8 KB round trip repeated, catches D-Cache / IDMA problems */
        step = 5U;
        ok = test_area(1000U, SD_BUF_BLOCKS, 0x44U, TEST_LOOPS, &g_sd_test.loops_ok);
    }
    if(ok) {
        /* step 6: throughput */
        step = 6U;
        ok = test_speed(1000U);
    }

    g_sd_test.passed    = ok ? 1U : 0U;
    g_sd_test.fail_step = ok ? 0U : step;
    g_sd_test.done      = 1U;
}

#endif /* SD_SELFTEST */
