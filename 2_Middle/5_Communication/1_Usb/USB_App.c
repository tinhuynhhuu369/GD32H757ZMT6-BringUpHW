/* USB composite MSC + HID keyboard + HID data on USBHS0 (PA11/PA12), full-speed,
   48 MHz from IRC48M. Hardware glue (drv_usb_hw.h) + init sequence of the GD examples. */
#include "USB_App.h"
#include "drv_usb_hw.h"
#include "drv_usbd_int.h"
#include "usbd_composite.h"
#include "standard_hid_core.h"
#include "usbd_hid_data.h"
#include "TIMER_Tick_Driver.h"
#include "BTN_Driver.h"

static usb_core_driver s_udev;

/* ---- drv_usb_hw.h hooks called by the GD USB library -------------------- */

/* USB PHY supply + USBHS0 clock + 48 MHz from IRC48M */
void usb_rcu_config(void)
{
    rcu_periph_clock_enable(RCU_PMU);
    pmu_usb_regulator_enable();
    pmu_usb_voltage_detector_enable();
    while(SET != pmu_flag_get(PMU_FLAG_USB33RF)) {   /* hangs: no USB PHY supply */
    }

    rcu_periph_clock_enable(RCU_USBHS0);

    rcu_osci_on(RCU_IRC48M);
    while(SUCCESS != rcu_osci_stab_wait(RCU_IRC48M)) {
    }
    rcu_usb48m_clock_config(IDX_USBHS0, RCU_USB48MSRC_IRC48M);
}

/* USB IRQ below SysTick (0) and the TIMER6 tick (1) */
void usb_intr_config(void)
{
    NVIC_SetPriority(USBHS0_IRQn, 2U);
    NVIC_EnableIRQ(USBHS0_IRQn);
}

/* TIMER2: free-running 16-bit counter at 1 MHz, polled by usb_udelay() */
void usb_timer_init(void)
{
    timer_parameter_struct p;

    rcu_periph_clock_enable(RCU_TIMER2);
    timer_struct_para_init(&p);
    p.prescaler = (uint16_t)(TMR_GetApb1TimerClock() / 1000000U - 1U);
    p.period    = 0xFFFFU;
    timer_init(TIMER2, &p);
    timer_enable(TIMER2);
}

/* polled, so it also works inside the USB ISR; usec < 65536 */
void usb_udelay(const uint32_t usec)
{
    uint16_t start = (uint16_t)TIMER_CNT(TIMER2);

    while((uint16_t)((uint16_t)TIMER_CNT(TIMER2) - start) < usec) {
    }
}

void usb_mdelay(const uint32_t msec)
{
    for(uint32_t i = 0U; i < msec; i++) {
        usb_udelay(1000U);
    }
}

/* ---- application -------------------------------------------------------- */

void USB_App_Init(void)
{
    usb_rcu_config();
    usb_timer_init();
    usb_para_init(&s_udev, USBHS0, USB_SPEED_FULL);
    usbd_init(&s_udev, &composite_desc, &composite_class);
    usb_intr_config();
}

/* button -> HID usage ID (USB HID Usage Tables, keyboard page) */
static const uint8_t s_keymap[BTN_COUNT] = {
    [BTN_HOME]   = 0x4AU,   /* Home */
    [BTN_RETURN] = 0x29U,   /* Esc */
    [BTN_OK]     = 0x28U,   /* Enter */
    [BTN_UP]     = 0x52U,   /* Up arrow */
    [BTN_DOWN]   = 0x51U,   /* Down arrow */
    [BTN_LEFT]   = 0x50U,   /* Left arrow */
    [BTN_RIGHT]  = 0x4FU,   /* Right arrow */
};

/* keyboard: each button press -> one key */
static void keyboard_task(void)
{
    standard_hid_handler *hid = (standard_hid_handler *)s_udev.dev.class_data[USBD_HID_INTERFACE];
    btn_id_t id;

    /* wait for the previous key (press + release) to finish */
    if((0U != hid->prev_transfer_complete) && BTN_GetPress(&id)) {
        /* key press report; the HID class sends the release report itself (hid_data_in) */
        hid->data[2] = s_keymap[id];
        (void)hid_report_send(&s_udev, hid->data, HID_IN_PACKET);
    }
}

/* remote buttons: character in a HID data report -> button press */
static void remote_buttons(const uint8_t *buf)
{
    for(uint32_t i = 0U; i < HID_DATA_PACKET; i++) {
        switch(buf[i] | 0x20U) {            /* | 0x20: 'W' == 'w' */
        case 'w': BTN_Inject(BTN_UP);     break;
        case 'a': BTN_Inject(BTN_LEFT);   break;
        case 's': BTN_Inject(BTN_DOWN);   break;
        case 'd': BTN_Inject(BTN_RIGHT);  break;
        case 'j': BTN_Inject(BTN_OK);     break;
        case 'k': BTN_Inject(BTN_RETURN); break;
        case 'l': BTN_Inject(BTN_HOME);   break;
        default:                          break;    /* spaces, padding, others */
        }
    }
}

/* HID data: "w a s d j k l" in a report press the buttons, then the report
   is sent back unchanged (echo) */
static void hid_data_task(void)
{
    static uint8_t buf[HID_DATA_PACKET];
    static bool    pending = false;     /* buf received, not sent back yet */

    if(!pending) {
        pending = hid_data_receive(&s_udev, buf);
        if(pending) {
            remote_buttons(buf);
        }
    }
    if(pending) {
        pending = !hid_data_send(&s_udev, buf);
    }
}

void USB_App_Task(bool buttons_to_keyboard)
{
    if((uint8_t)USBD_CONFIGURED == s_udev.dev.cur_status) {
        if(buttons_to_keyboard) {
            keyboard_task();
        }
        hid_data_task();
    }
}

void USBHS0_IRQHandler(void)
{
    usbd_isr(&s_udev);
}
