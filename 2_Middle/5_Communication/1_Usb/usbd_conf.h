/* USB device config: composite MSC (interface 0) + HID keyboard (interface 1)
   + HID data for the PC app (interface 2) */
#ifndef USBD_CONF_H
#define USBD_CONF_H

#include "usb_conf.h"

#define USBD_CFG_MAX_NUM        1U
#define USBD_ITF_MAX_NUM        3U

/* MSC: interface 0, EP1 IN/OUT bulk */
#define USBD_MSC_INTERFACE      0U
#define MSC_IN_EP               EP1_IN
#define MSC_OUT_EP              EP1_OUT
#define MSC_DATA_PACKET_SIZE    64U         /* full-speed bulk */
#define MSC_MEDIA_PACKET_SIZE   8192U
#define MEM_LUN_NUM             1

/* HID keyboard: interface 1, EP2 IN interrupt */
#define USBD_HID_INTERFACE      1U
#define HID_IN_EP               EP2_IN
#define HID_IN_PACKET           8U

/* HID data (vendor-defined, no report ID): interface 2, EP3 IN/OUT interrupt */
#define USBD_HID_DATA_INTERFACE 2U
#define HID_DATA_IN_EP          EP3_IN
#define HID_DATA_OUT_EP         EP3_OUT
#define HID_DATA_PACKET         64U         /* report size, both directions */

#endif /* USBD_CONF_H */
