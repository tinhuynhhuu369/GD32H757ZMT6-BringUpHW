/* USB device / MSC class config (from GigaDevice example msc_udisk) */
#ifndef USBD_CONF_H
#define USBD_CONF_H

#include "usb_conf.h"

#define USBD_CFG_MAX_NUM        1U
#define USBD_ITF_MAX_NUM        1U

#define USBD_MSC_INTERFACE      0U
#define MSC_IN_EP               EP1_IN
#define MSC_OUT_EP              EP1_OUT
#define MSC_DATA_PACKET_SIZE    64U         /* full-speed bulk */
#define MSC_MEDIA_PACKET_SIZE   8192U
#define MEM_LUN_NUM             1

#endif /* USBD_CONF_H */
