#ifndef __USB_APP_H__
#define __USB_APP_H__

#include <stdbool.h>

/* USB composite device on USBHS0 full-speed, PA11/PA12:
   MSC (microSD card, SD_Driver) + HID keyboard (front-panel buttons)
   + HID data for the PC app (Tools/hid_app.py / hid_gui.py) */
void USB_App_Init(void);

/* main loop, once enumerated:
   - HID data: "w a s d j k l" press the buttons (BTN_Inject), report echoed back
   - buttons_to_keyboard = true: button presses are taken here and sent as keys;
     false: they are left in the queue for the application (BTN_Screen) */
void USB_App_Task(bool buttons_to_keyboard);

#endif /* __USB_APP_H__ */
