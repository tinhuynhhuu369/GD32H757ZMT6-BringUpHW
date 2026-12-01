#ifndef USBD_HID_DATA_H
#define USBD_HID_DATA_H

#include <stdbool.h>
#include "usbd_core.h"

/* vendor-defined HID (usage page 0xFF00): one 64-byte report each way, no report ID.
   Not claimed by Windows, so a PC app (hidapi) can open it. */

#define HID_DATA_REPORT_DESC_LEN    25U

extern usb_class_core hid_data_class;

/* send one HID_DATA_PACKET report to the PC; false if the previous one is still pending */
bool hid_data_send(usb_dev *udev, const uint8_t *buf);

/* copy the last report received from the PC into buf (HID_DATA_PACKET bytes);
   false if nothing new. The next report is accepted only after this call. */
bool hid_data_receive(usb_dev *udev, uint8_t *buf);

#endif /* USBD_HID_DATA_H */
