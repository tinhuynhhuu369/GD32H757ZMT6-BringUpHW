/* Composite device:
     interface 0  MSC           vendor usbd_msc_core      EP1 IN/OUT bulk
     interface 1  HID keyboard  vendor standard_hid_core  EP2 IN
     interface 2  HID data      usbd_hid_data (PC app)    EP3 IN/OUT
   This file only owns the device/config descriptors and forwards each callback
   to the class that owns the interface (EPn belongs to interface n-1). */
#include "usbd_composite.h"
#include "usbd_msc_core.h"
#include "standard_hid_core.h"
#include "usbd_hid_data.h"

#define USBD_VID    0x28E9U
#define USBD_PID    0x0391U     /* change it when the interface set changes: Windows caches per VID/PID */

typedef struct {
    usb_desc_config config;
    usb_desc_itf    msc_itf;
    usb_desc_ep     msc_epin;
    usb_desc_ep     msc_epout;
    usb_desc_itf    hid_itf;
    usb_desc_hid    hid;
    usb_desc_ep     hid_epin;
    usb_desc_itf    data_itf;
    usb_desc_hid    data_hid;
    usb_desc_ep     data_epin;
    usb_desc_ep     data_epout;
} composite_config_desc_t;

/* the descriptor is sent as raw bytes: no padding allowed */
_Static_assert(sizeof(composite_config_desc_t) == (9U + (9U + 7U + 7U) + (9U + 9U + 7U) + (9U + 9U + 7U + 7U)),
               "composite config descriptor must be packed");

static const usb_desc_dev s_dev_desc = {
    .header                = {.bLength = USB_DEV_DESC_LEN, .bDescriptorType = USB_DESCTYPE_DEV},
    .bcdUSB                = 0x0200U,
    .bDeviceClass          = 0x00U,     /* class defined per interface */
    .bDeviceSubClass       = 0x00U,
    .bDeviceProtocol       = 0x00U,
    .bMaxPacketSize0       = USB_FS_EP0_MAX_LEN,
    .idVendor              = USBD_VID,
    .idProduct             = USBD_PID,
    .bcdDevice             = 0x0100U,
    .iManufacturer         = STR_IDX_MFC,
    .iProduct              = STR_IDX_PRODUCT,
    .iSerialNumber         = STR_IDX_SERIAL,
    .bNumberConfigurations = USBD_CFG_MAX_NUM
};

static const composite_config_desc_t s_config_desc = {
    .config = {
        .header              = {.bLength = sizeof(usb_desc_config), .bDescriptorType = USB_DESCTYPE_CONFIG},
        .wTotalLength        = sizeof(composite_config_desc_t),
        .bNumInterfaces      = USBD_ITF_MAX_NUM,
        .bConfigurationValue = 0x01U,
        .iConfiguration      = 0x00U,
        .bmAttributes        = 0xC0U,
        .bMaxPower           = 0x32U
    },
    .msc_itf = {
        .header              = {.bLength = sizeof(usb_desc_itf), .bDescriptorType = USB_DESCTYPE_ITF},
        .bInterfaceNumber    = USBD_MSC_INTERFACE,
        .bAlternateSetting   = 0x00U,
        .bNumEndpoints       = 0x02U,
        .bInterfaceClass     = USB_CLASS_MSC,
        .bInterfaceSubClass  = USB_MSC_SUBCLASS_SCSI,
        .bInterfaceProtocol  = USB_MSC_PROTOCOL_BBB,
        .iInterface          = 0x00U
    },
    .msc_epin = {
        .header              = {.bLength = sizeof(usb_desc_ep), .bDescriptorType = USB_DESCTYPE_EP},
        .bEndpointAddress    = MSC_IN_EP,
        .bmAttributes        = USB_EP_ATTR_BULK,
        .wMaxPacketSize      = MSC_DATA_PACKET_SIZE,
        .bInterval           = 0x00U
    },
    .msc_epout = {
        .header              = {.bLength = sizeof(usb_desc_ep), .bDescriptorType = USB_DESCTYPE_EP},
        .bEndpointAddress    = MSC_OUT_EP,
        .bmAttributes        = USB_EP_ATTR_BULK,
        .wMaxPacketSize      = MSC_DATA_PACKET_SIZE,
        .bInterval           = 0x00U
    },
    .hid_itf = {
        .header              = {.bLength = sizeof(usb_desc_itf), .bDescriptorType = USB_DESCTYPE_ITF},
        .bInterfaceNumber    = USBD_HID_INTERFACE,
        .bAlternateSetting   = 0x00U,
        .bNumEndpoints       = 0x01U,
        .bInterfaceClass     = USB_HID_CLASS,
        .bInterfaceSubClass  = USB_HID_SUBCLASS_BOOT_ITF,
        .bInterfaceProtocol  = USB_HID_PROTOCOL_KEYBOARD,
        .iInterface          = 0x00U
    },
    .hid = {
        .header              = {.bLength = sizeof(usb_desc_hid), .bDescriptorType = USB_DESCTYPE_HID},
        .bcdHID              = 0x0111U,
        .bCountryCode        = 0x00U,
        .bNumDescriptors     = 0x01U,
        .bDescriptorType     = USB_DESCTYPE_REPORT,
        .wDescriptorLength   = USB_HID_REPORT_DESC_LEN
    },
    .hid_epin = {
        .header              = {.bLength = sizeof(usb_desc_ep), .bDescriptorType = USB_DESCTYPE_EP},
        .bEndpointAddress    = HID_IN_EP,
        .bmAttributes        = USB_EP_ATTR_INT,
        .wMaxPacketSize      = HID_IN_PACKET,
        .bInterval           = 0x0AU    /* 10 ms */
    },
    .data_itf = {
        .header              = {.bLength = sizeof(usb_desc_itf), .bDescriptorType = USB_DESCTYPE_ITF},
        .bInterfaceNumber    = USBD_HID_DATA_INTERFACE,
        .bAlternateSetting   = 0x00U,
        .bNumEndpoints       = 0x02U,
        .bInterfaceClass     = USB_HID_CLASS,
        .bInterfaceSubClass  = 0x00U,   /* no boot interface */
        .bInterfaceProtocol  = 0x00U,
        .iInterface          = 0x00U
    },
    .data_hid = {
        .header              = {.bLength = sizeof(usb_desc_hid), .bDescriptorType = USB_DESCTYPE_HID},
        .bcdHID              = 0x0111U,
        .bCountryCode        = 0x00U,
        .bNumDescriptors     = 0x01U,
        .bDescriptorType     = USB_DESCTYPE_REPORT,
        .wDescriptorLength   = HID_DATA_REPORT_DESC_LEN
    },
    .data_epin = {
        .header              = {.bLength = sizeof(usb_desc_ep), .bDescriptorType = USB_DESCTYPE_EP},
        .bEndpointAddress    = HID_DATA_IN_EP,
        .bmAttributes        = USB_EP_ATTR_INT,
        .wMaxPacketSize      = HID_DATA_PACKET,
        .bInterval           = 0x01U
    },
    .data_epout = {
        .header              = {.bLength = sizeof(usb_desc_ep), .bDescriptorType = USB_DESCTYPE_EP},
        .bEndpointAddress    = HID_DATA_OUT_EP,
        .bmAttributes        = USB_EP_ATTR_INT,
        .wMaxPacketSize      = HID_DATA_PACKET,
        .bInterval           = 0x01U
    }
};

/* strings (language, manufacturer, product, serial) reused from the vendor MSC class */
extern void *const usbd_msc_strings[];

usb_desc composite_desc = {
    .dev_desc    = (uint8_t *)&s_dev_desc,
    .config_desc = (uint8_t *)&s_config_desc,
    .strings     = usbd_msc_strings
};

/* interface number -> class */
static usb_class_core *const s_itf_class[USBD_ITF_MAX_NUM] = {
    [USBD_MSC_INTERFACE]      = &msc_class,
    [USBD_HID_INTERFACE]      = &usbd_hid_cb,
    [USBD_HID_DATA_INTERFACE] = &hid_data_class,
};

/* endpoint number n belongs to interface n-1 (EP1 MSC, EP2 keyboard, EP3 data) */
_Static_assert((EP_ID(MSC_IN_EP) == USBD_MSC_INTERFACE + 1U) && (EP_ID(MSC_OUT_EP) == USBD_MSC_INTERFACE + 1U) &&
               (EP_ID(HID_IN_EP) == USBD_HID_INTERFACE + 1U) &&
               (EP_ID(HID_DATA_IN_EP) == USBD_HID_DATA_INTERFACE + 1U) &&
               (EP_ID(HID_DATA_OUT_EP) == USBD_HID_DATA_INTERFACE + 1U),
               "endpoint numbering must follow interface numbering");

static usb_class_core *class_of_ep(uint8_t ep)
{
    uint8_t itf = (uint8_t)(EP_ID(ep) - 1U);
    return (itf < USBD_ITF_MAX_NUM) ? s_itf_class[itf] : &msc_class;
}

static uint8_t composite_init(usb_dev *udev, uint8_t config_index)
{
    for(uint8_t i = 0U; i < USBD_ITF_MAX_NUM; i++) {
        (void)s_itf_class[i]->init(udev, config_index);
    }
    return USBD_OK;
}

static uint8_t composite_deinit(usb_dev *udev, uint8_t config_index)
{
    for(uint8_t i = 0U; i < USBD_ITF_MAX_NUM; i++) {
        (void)s_itf_class[i]->deinit(udev, config_index);
    }
    return USBD_OK;
}

/* interface requests go by wIndex = interface, endpoint requests by wIndex = endpoint */
static uint8_t composite_req(usb_dev *udev, usb_req *req)
{
    uint8_t idx = BYTE_LOW(req->wIndex);

    if((uint8_t)USB_RECPTYPE_EP == (req->bmRequestType & (uint8_t)USB_RECPTYPE_MASK)) {
        return class_of_ep(idx)->req_proc(udev, req);
    }
    return (idx < USBD_ITF_MAX_NUM) ? s_itf_class[idx]->req_proc(udev, req) : (uint8_t)USBD_FAIL;
}

static uint8_t composite_data_in(usb_dev *udev, uint8_t ep_num)
{
    return class_of_ep(ep_num)->data_in(udev, ep_num);
}

/* only MSC (EP1) and HID data (EP3) have OUT endpoints */
static uint8_t composite_data_out(usb_dev *udev, uint8_t ep_num)
{
    return class_of_ep(ep_num)->data_out(udev, ep_num);
}

usb_class_core composite_class = {
    .init     = composite_init,
    .deinit   = composite_deinit,
    .req_proc = composite_req,
    .data_in  = composite_data_in,
    .data_out = composite_data_out
};
