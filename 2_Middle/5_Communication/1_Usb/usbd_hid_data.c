/* Vendor-defined HID class: HID_DATA_PACKET bytes IN + OUT on interrupt EPs.
   Callbacks run in the USB ISR; hid_data_send/receive are called from the main loop. */
#include "usbd_hid_data.h"
#include "usb_hid.h"
#include <string.h>

static const uint8_t s_report_desc[] = {
    0x06U, 0x00U, 0xFFU,            /* USAGE_PAGE (Vendor Defined 0xFF00) */
    0x09U, 0x01U,                   /* USAGE (1)                          */
    0xA1U, 0x01U,                   /* COLLECTION (Application)           */
    0x15U, 0x00U,                   /*   LOGICAL_MINIMUM (0)              */
    0x26U, 0xFFU, 0x00U,            /*   LOGICAL_MAXIMUM (255)            */
    0x75U, 0x08U,                   /*   REPORT_SIZE (8)                  */
    0x95U, HID_DATA_PACKET,         /*   REPORT_COUNT (64)                */
    0x09U, 0x01U,                   /*   USAGE (1)                        */
    0x81U, 0x02U,                   /*   INPUT (Data,Var,Abs)   device->PC */
    0x09U, 0x01U,                   /*   USAGE (1)                        */
    0x91U, 0x02U,                   /*   OUTPUT (Data,Var,Abs)  PC->device */
    0xC0U                           /* END_COLLECTION                     */
};
_Static_assert(sizeof(s_report_desc) == HID_DATA_REPORT_DESC_LEN, "fix HID_DATA_REPORT_DESC_LEN");

/* HID class descriptor (answer to GET_DESCRIPTOR(HID)), same as in the config descriptor */
static const usb_desc_hid s_hid_desc = {
    .header            = {.bLength = sizeof(usb_desc_hid), .bDescriptorType = USB_DESCTYPE_HID},
    .bcdHID            = 0x0111U,
    .bCountryCode      = 0x00U,
    .bNumDescriptors   = 0x01U,
    .bDescriptorType   = USB_DESCTYPE_REPORT,
    .wDescriptorLength = HID_DATA_REPORT_DESC_LEN
};

static const usb_desc_ep s_ep_in = {
    .header           = {.bLength = sizeof(usb_desc_ep), .bDescriptorType = USB_DESCTYPE_EP},
    .bEndpointAddress = HID_DATA_IN_EP,
    .bmAttributes     = USB_EP_ATTR_INT,
    .wMaxPacketSize   = HID_DATA_PACKET,
    .bInterval        = 0x01U
};

static const usb_desc_ep s_ep_out = {
    .header           = {.bLength = sizeof(usb_desc_ep), .bDescriptorType = USB_DESCTYPE_EP},
    .bEndpointAddress = HID_DATA_OUT_EP,
    .bmAttributes     = USB_EP_ATTR_INT,
    .wMaxPacketSize   = HID_DATA_PACKET,
    .bInterval        = 0x01U
};

static struct {
    uint8_t          rx[HID_DATA_PACKET];
    uint8_t          tx[HID_DATA_PACKET];
    volatile uint8_t rx_ready;      /* set in ISR: rx holds a new report */
    volatile uint8_t tx_busy;       /* cleared in ISR: IN report delivered */
    uint8_t          idle;
    uint8_t          protocol;
} s_hid;

static uint8_t hid_data_init(usb_dev *udev, uint8_t config_index)
{
    (void)config_index;
    memset(&s_hid, 0, sizeof(s_hid));
    usbd_ep_setup(udev, &s_ep_in);
    usbd_ep_setup(udev, &s_ep_out);
    usbd_ep_recev(udev, HID_DATA_OUT_EP, s_hid.rx, HID_DATA_PACKET);
    return USBD_OK;
}

static uint8_t hid_data_deinit(usb_dev *udev, uint8_t config_index)
{
    (void)config_index;
    usbd_ep_clear(udev, HID_DATA_IN_EP);
    usbd_ep_clear(udev, HID_DATA_OUT_EP);
    s_hid.rx_ready = 0U;
    s_hid.tx_busy  = 0U;
    return USBD_OK;
}

static uint8_t hid_data_req(usb_dev *udev, usb_req *req)
{
    usb_transc *transc = &udev->dev.transc_in[0];

    switch(req->bRequest) {
    case GET_IDLE:
        transc->xfer_buf   = &s_hid.idle;
        transc->remain_len = 1U;
        break;
    case GET_PROTOCOL:
        transc->xfer_buf   = &s_hid.protocol;
        transc->remain_len = 1U;
        break;
    case SET_IDLE:
        s_hid.idle = (uint8_t)(req->wValue >> 8);
        break;
    case SET_PROTOCOL:
        s_hid.protocol = (uint8_t)req->wValue;
        break;
    case USB_GET_DESCRIPTOR:
        if(USB_DESCTYPE_REPORT == (req->wValue >> 8)) {
            transc->xfer_buf   = (uint8_t *)s_report_desc;
            transc->remain_len = USB_MIN(sizeof(s_report_desc), req->wLength);
        } else if(USB_DESCTYPE_HID == (req->wValue >> 8)) {
            transc->xfer_buf   = (uint8_t *)&s_hid_desc;
            transc->remain_len = USB_MIN(sizeof(s_hid_desc), req->wLength);
        } else {
            return USBD_FAIL;
        }
        break;
    default:
        return USBD_FAIL;
    }
    return USBD_OK;
}

static uint8_t hid_data_in(usb_dev *udev, uint8_t ep_num)
{
    (void)udev;
    (void)ep_num;
    s_hid.tx_busy = 0U;
    return USBD_OK;
}

static uint8_t hid_data_out(usb_dev *udev, uint8_t ep_num)
{
    (void)udev;
    (void)ep_num;
    /* OUT EP stays NAKed until hid_data_receive() re-arms it */
    s_hid.rx_ready = 1U;
    return USBD_OK;
}

usb_class_core hid_data_class = {
    .init     = hid_data_init,
    .deinit   = hid_data_deinit,
    .req_proc = hid_data_req,
    .data_in  = hid_data_in,
    .data_out = hid_data_out
};

bool hid_data_send(usb_dev *udev, const uint8_t *buf)
{
    if(0U != s_hid.tx_busy) {
        return false;
    }
    memcpy(s_hid.tx, buf, HID_DATA_PACKET);
    s_hid.tx_busy = 1U;
    usbd_ep_send(udev, HID_DATA_IN_EP, s_hid.tx, HID_DATA_PACKET);
    return true;
}

bool hid_data_receive(usb_dev *udev, uint8_t *buf)
{
    if(0U == s_hid.rx_ready) {
        return false;
    }
    memcpy(buf, s_hid.rx, HID_DATA_PACKET);
    s_hid.rx_ready = 0U;
    usbd_ep_recev(udev, HID_DATA_OUT_EP, s_hid.rx, HID_DATA_PACKET);
    return true;
}
