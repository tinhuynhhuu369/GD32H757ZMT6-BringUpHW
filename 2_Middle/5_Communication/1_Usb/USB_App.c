/* USB MSC device on USBHS0 (PA11/PA12), full-speed, 48 MHz from IRC48M.
   Hardware glue (drv_usb_hw.h) + init sequence of the GD example msc_udisk. */
#include "USB_App.h"
#include "drv_usb_hw.h"
#include "drv_usbd_int.h"
#include "usbd_msc_core.h"
#include "TIMER_Tick_Driver.h"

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
    usbd_init(&s_udev, &msc_desc, &msc_class);
    usb_intr_config();
}

void USBHS0_IRQHandler(void)
{
    usbd_isr(&s_udev);
}
