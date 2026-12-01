/* MSC storage: microSD / TF card (SDIO0, SD_Driver), one LUN.

   - The SCSI layer (usbd_msc_scsi.c, patched "modified: block addressing")
     passes block_addr as a BLOCK address (LBA, 512 B), not a byte offset:
     a byte offset overflows uint32_t for cards > 4 GB.
   - mem_read / mem_write run inside the USBHS0 ISR (priority 2). SD_Driver
     waits for the SDIO0 IRQ (priority 1) to end each DMA transfer, so this is
     fine, but the USB ISR is blocked for the duration of each card access
     (up to ~250 ms on a slow write).
   - The card is initialised by SD_Init() in main.c before USB_App_Init(). */
#include "usbd_msc_mem.h"
#include "SD_Driver.h"

#define BLOCK_SIZE      SD_BLOCK_SIZE       /* 512 */

/* debug (Live Watch): what the host asked and what the SD layer answered */
typedef struct {
    uint32_t   ready_calls;     /* TEST UNIT READY / READ CAPACITY / READ10 / WRITE10 */
    uint32_t   ready_fail;      /* mem_ready() returned -1 -> host sees "no media" */
    sd_state_t last_state;      /* SD_GetState() seen by the USB ISR */
    uint32_t   block_count;     /* SD_GetBlockCount() seen by the USB ISR */
    uint32_t   read_calls;
    uint32_t   read_fail;
    uint32_t   last_read_blk;
    uint16_t   last_read_n;
    uint32_t   write_calls;
    uint32_t   write_fail;
    uint32_t   last_write_blk;
} msc_debug_t;

volatile msc_debug_t g_msc_dbg;

static const int8_t s_inquiry[USBD_STD_INQUIRY_LENGTH] = {
    0x00, 0x80, 0x00, 0x01, (USBD_STD_INQUIRY_LENGTH - 5U), 0x00, 0x00, 0x00,
    'G', 'D', '3', '2', ' ', ' ', ' ', ' ',                                    /* vendor   */
    'S', 'D', ' ', 'c', 'a', 'r', 'd', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', /* product  */
    '1', '.', '0', '0'                                                         /* revision */
};

/* card already initialised by SD_Init() */
static int8_t storage_init(uint8_t lun)
{
    (void)lun;
    return 0;
}

/* 0 = medium present. Also refreshes the capacity: READ CAPACITY / READ FORMAT
   CAPACITIES read mem_block_len right after calling this (patched SCSI layer).
   Not ready -> the host gets NOT READY / MEDIUM NOT PRESENT ("no media"). */
static int8_t storage_ready(uint8_t lun)
{
    (void)lun;

    sd_state_t st = SD_GetState();

    usbd_mem_fops->mem_block_len[0] = SD_GetBlockCount(); /* 0 if not ready */

    g_msc_dbg.ready_calls++;
    g_msc_dbg.last_state  = st;
    g_msc_dbg.block_count = usbd_mem_fops->mem_block_len[0];

    if(SD_STATE_READY != st) {
        g_msc_dbg.ready_fail++;
        return -1;
    }
    return 0;
}

/* the slot has no write-protect pin */
static int8_t storage_protected(uint8_t lun)
{
    (void)lun;
    return 0;
}

static int8_t storage_read(uint8_t lun, uint8_t *buf, uint32_t block_addr, uint16_t block_len)
{
    (void)lun;
    g_msc_dbg.read_calls++;
    g_msc_dbg.last_read_blk = block_addr;
    g_msc_dbg.last_read_n   = block_len;
    if(!SD_ReadBlocks(buf, block_addr, block_len)) {
        g_msc_dbg.read_fail++;
        return -1;
    }
    return 0;
}

static int8_t storage_write(uint8_t lun, uint8_t *buf, uint32_t block_addr, uint16_t block_len)
{
    (void)lun;
    g_msc_dbg.write_calls++;
    g_msc_dbg.last_write_blk = block_addr;
    if(!SD_WriteBlocks(buf, block_addr, block_len)) {
        g_msc_dbg.write_fail++;
        return -1;
    }
    return 0;
}

static int8_t storage_maxlun(void)
{
    return MEM_LUN_NUM - 1;
}

static usbd_mem_cb s_storage = {
    .mem_init         = storage_init,
    .mem_ready        = storage_ready,
    .mem_protected    = storage_protected,
    .mem_read         = storage_read,
    .mem_write        = storage_write,
    .mem_maxlun       = storage_maxlun,
    .mem_inquiry_data = {(uint8_t *)s_inquiry},
    .mem_block_size   = {BLOCK_SIZE},
    .mem_block_len    = {0U}                /* set by storage_ready() */
};

usbd_mem_cb *usbd_mem_fops = &s_storage;
