#ifndef USBD_COMPOSITE_H
#define USBD_COMPOSITE_H

#include "usbd_core.h"

/* composite device: MSC + HID keyboard + HID data (see usbd_composite.c) */
extern usb_desc       composite_desc;
extern usb_class_core composite_class;

#endif /* USBD_COMPOSITE_H */
