/* MSC storage: 128 KB RAM disk (contents lost on reset).
   The SCSI layer checks the address range and passes blk_addr as a BYTE offset. */
#include "usbd_msc_mem.h"
#include <string.h>

#define BLOCK_SIZE      512U
#define BLOCK_NUM       256U

static uint8_t s_disk[BLOCK_SIZE * BLOCK_NUM];

static const int8_t s_inquiry[USBD_STD_INQUIRY_LENGTH] = {
    0x00, 0x80, 0x00, 0x01, (USBD_STD_INQUIRY_LENGTH - 5U), 0x00, 0x00, 0x00,
    'G', 'D', '3', '2', ' ', ' ', ' ', ' ',                                    /* vendor   */
    'R', 'A', 'M', ' ', 'd', 'i', 's', 'k', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', /* product  */
    '1', '.', '0', '0'                                                         /* revision */
};

static int8_t storage_ok(uint8_t lun)
{
    (void)lun;
    return 0;
}

static int8_t storage_maxlun(void)
{
    return MEM_LUN_NUM - 1;
}

static int8_t storage_read(uint8_t lun, uint8_t *buf, uint32_t addr, uint16_t blk_len)
{
    (void)lun;
    memcpy(buf, &s_disk[addr], (uint32_t)blk_len * BLOCK_SIZE);
    return 0;
}

static int8_t storage_write(uint8_t lun, uint8_t *buf, uint32_t addr, uint16_t blk_len)
{
    (void)lun;
    memcpy(&s_disk[addr], buf, (uint32_t)blk_len * BLOCK_SIZE);
    return 0;
}

static usbd_mem_cb s_storage = {
    .mem_init         = storage_ok,
    .mem_ready        = storage_ok,
    .mem_protected    = storage_ok,     /* 0 = not write-protected */
    .mem_read         = storage_read,
    .mem_write        = storage_write,
    .mem_maxlun       = storage_maxlun,
    .mem_inquiry_data = {(uint8_t *)s_inquiry},
    .mem_block_size   = {BLOCK_SIZE},
    .mem_block_len    = {BLOCK_NUM}
};

usbd_mem_cb *usbd_mem_fops = &s_storage;
