/* USB core config: USBHS0 (PA11/PA12), full-speed, on-chip FS PHY, device mode.
   Derived from GigaDevice example msc_udisk (GD32H73x_75x Firmware Library V1.6.0,
   BSD-3-Clause, Copyright (c) 2026 GigaDevice Semiconductor Inc.) */
#ifndef USB_CONF_H
#define USB_CONF_H

#include "gd32h73x_75x.h"

#define USE_DEVICE_MODE
#define USB_EMBEDDED_FS_PHY_ENABLED

/* FIFO sizes in 32-bit words (total <= 1024) */
#define RX_FIFO_SIZE        512U
#define TX0_FIFO_SIZE       128U
#define TX1_FIFO_SIZE       256U        /* EP1 IN: MSC */
#define TX2_FIFO_SIZE       64U         /* EP2 IN: HID keyboard */
#define TX3_FIFO_SIZE       64U         /* EP3 IN: HID data */
#define TX4_FIFO_SIZE       0U
#define TX5_FIFO_SIZE       0U
#define TX6_FIFO_SIZE       0U
#define TX7_FIFO_SIZE       0U

#define USB_SOF_OUTPUT      1U
#define USB_LOW_POWER       0U

/* IAR: nothing needed for 4-byte alignment */
#define __ALIGN_BEGIN
#define __ALIGN_END

#endif /* USB_CONF_H */
