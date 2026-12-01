#include "target.h"
#include "timer.h"
#include "esp32c3\esp32\port\fsc_at_adapter.h"

#include "r_sci_uart.h"
#include "r_uart_api.h"

#if (SCI_UART_CFG_DTC_SUPPORTED)
#include "r_dtc.h"
#include "r_transfer_api.h"
#endif

#include "gpio.h"
#include "serial.h"
#include "TimerApp.h"

#define SCI_UART_OPEN   (0x53434955U)

///////////////////////////////////////////////////////////////

#if (SCI_UART_CFG_DTC_SUPPORTED)

dtc_instance_ctrl_t g_uart_bt_tx_transfer_ctrl;

transfer_info_t g_uart_bt_tx_transfer_info =
{
    .transfer_settings_word_b.dest_addr_mode = TRANSFER_ADDR_MODE_FIXED,
    .transfer_settings_word_b.repeat_area    = TRANSFER_REPEAT_AREA_SOURCE,
    .transfer_settings_word_b.irq            = TRANSFER_IRQ_END,
    .transfer_settings_word_b.chain_mode     = TRANSFER_CHAIN_MODE_DISABLED,
    .transfer_settings_word_b.src_addr_mode  = TRANSFER_ADDR_MODE_INCREMENTED,
    .transfer_settings_word_b.size           = TRANSFER_SIZE_1_BYTE,
    .transfer_settings_word_b.mode           = TRANSFER_MODE_NORMAL,
    .p_dest                                  = (void *) NULL,
    .p_src                                   = (void const *) NULL,
    .num_blocks                              = 0,
    .length                                  = 0,
};

const dtc_extended_cfg_t g_uart_bt_tx_transfer_cfg_extend =
{
    .activation_source   = VECTOR_NUMBER_SCI5_TXI,
};

const transfer_cfg_t g_uart_bt_tx_transfer_cfg =
{
    .p_info              = &g_uart_bt_tx_transfer_info,
    .p_extend            = &g_uart_bt_tx_transfer_cfg_extend,
};

const transfer_instance_t g_uart_bt_tx_transfer =
{
    .p_ctrl        = &g_uart_bt_tx_transfer_ctrl,
    .p_cfg         = &g_uart_bt_tx_transfer_cfg,
    .p_api         = &g_transfer_on_dtc
};

#endif

///////////////////////////////////////////////////////////////

static void g_uart_bt_callback(uart_callback_args_t *p_args);

baud_setting_t g_uart_bt_baud_setting =
{
    /* Baud rate calculated with 0.014% error. */
    .semr_baudrate_bits_b.abcse = 0,
    .semr_baudrate_bits_b.abcs = 0,
    .semr_baudrate_bits_b.bgdm = 1,
    .cks = 0,
    .brr = 38,
    .mddr = (uint8_t) 184,
    .semr_baudrate_bits_b.brme = true
};

const sci_uart_extended_cfg_t g_uart_bt_cfg_extend =
{
    .clock              = SCI_UART_CLOCK_INT,
    .rx_edge_start      = SCI_UART_START_BIT_LOW_LEVEL,
    .noise_cancel       = SCI_UART_NOISE_CANCELLATION_ENABLE,
    .rx_fifo_trigger    = SCI_UART_RX_FIFO_TRIGGER_MAX,
    .p_baud_setting     = &g_uart_bt_baud_setting,
    .flow_control       = SCI_UART_FLOW_CONTROL_RTS,
    .flow_control_pin   = (bsp_io_port_pin_t) UINT16_MAX,
    
    .rs485_setting =
    {
        .enable         = SCI_UART_RS485_DISABLE,
        .polarity       = SCI_UART_RS485_DE_POLARITY_HIGH,
        .de_control_pin = (bsp_io_port_pin_t) UINT16_MAX,
    },
};

sci_uart_instance_ctrl_t g_uart_bt_ctrl;

uart_cfg_t g_uart_bt_cfg =
{
    .channel            = UART5,
    .data_bits          = UART_DATA_BITS_8,
    .parity             = UART_PARITY_OFF,
    .stop_bits          = UART_STOP_BITS_1,
    
    .p_context          = NULL,
    .p_extend           = &g_uart_bt_cfg_extend,
    
    .fifo = 1,
    
#if (SCI_UART_CFG_DTC_SUPPORTED)
    .p_transfer_tx      = &g_uart_bt_tx_transfer,
#else
    .p_transfer_tx      = NULL,
#endif
    .p_transfer_rx      = NULL,
    
    .p_callback         = g_uart_bt_callback,
    
    .rxi_irq            = VECTOR_NUMBER_SCI5_RXI,
    .eri_irq            = VECTOR_NUMBER_SCI5_ERI,
    .txi_irq            = VECTOR_NUMBER_SCI5_TXI,
    .tei_irq            = VECTOR_NUMBER_SCI5_TEI,
    
    .rxi_ipl            = (15),
    .eri_ipl            = (15),
    .txi_ipl            = (15),
    .tei_ipl            = (15),
};

/*=============================================================================
*
*   @section Macros
*
/=============================================================================*/

/*=============================================================================
*
*   @section Static data
*
/=============================================================================*/
static uart_rx_handler_t rx_handle = NULL;

uint8_t g_uart_bt_tx_event_done = 0;

static void g_uart_bt_callback(uart_callback_args_t *p_args)
{
    if (p_args->event == UART_EVENT_TX_DATA_EMPTY ||
        p_args->event == UART_EVENT_TX_COMPLETE)
    {
        g_uart_bt_tx_event_done = 1;
    }
    
    else if (p_args->event == UART_EVENT_RX_CHAR)
    {
        if (rx_handle)
        {
            rx_handle((const uint8_t*)&p_args->data, 1);
        }
    }
}

static void reset_pin_init(void)
{
    R_IOPORT_PinCfg(RA_GPIO_PORTPIN(BT_RSTN_PORT, BT_RSTN_PIN), BT_RSTN_PIN_AF);
            
    //__Set_Gpio_Pin(BT_RSTN_PORT, BT_RSTN_PIN);
    //DelayMsNop(10);
    DelayMsNop(500);
    __Clear_Gpio_Pin(BT_RSTN_PORT, BT_RSTN_PIN);
    DelayMsNop(500);
    __Set_Gpio_Pin(BT_RSTN_PORT, BT_RSTN_PIN);
}

static void set_peripheral_power(void)
{
    #if USE_FEASCOM_BT
        ;
    #else
        DelayMsNop(500);
        R_IOPORT_PinCfg(RA_GPIO_PORTPIN(PERIPHERALS_PWR_PORT, PERIPHERALS_PWR_PIN), PERIPHERALS_PWR_PIN_AF);     
        __Clear_Gpio_Pin(PERIPHERALS_PWR_PORT, PERIPHERALS_PWR_PIN);
        DelayMsNop(500);
    #endif
}


int serial_init(target_uart_t uart, uint32_t baud)
{
    set_peripheral_power();
    reset_pin_init();
    
    if (uart == (target_uart_t) (BT_UART_INSTANCE))
    {
        fsp_err_t err;

        err = R_IOPORT_PinCfg(RA_GPIO_PORTPIN(BT_UART_PORT, BT_UART_TX_PIN), BT_UART_PIN_AF);
        if (FSP_SUCCESS != err) return -1;

        err = R_IOPORT_PinCfg(RA_GPIO_PORTPIN(BT_UART_PORT, BT_UART_RX_PIN), BT_UART_PIN_AF);
        if (FSP_SUCCESS != err) return -1;

        /* Calculate baud rate */
        err = R_SCI_UART_BaudCalculate(baud, true, 3000, &g_uart_bt_baud_setting);
        if (FSP_SUCCESS != err)
        {
            err = R_SCI_UART_BaudCalculate(baud, false, 3000, &g_uart_bt_baud_setting);
            if (FSP_SUCCESS != err) return -1;
        }

        /* Open UART if not already open */
        if (g_uart_bt_ctrl.open != SCI_UART_OPEN)
        {
            err = R_SCI_UART_Open(&g_uart_bt_ctrl, &g_uart_bt_cfg);
            if (FSP_SUCCESS != err) return -1;
        }

        /* Apply baud rate */
        err = R_SCI_UART_BaudSet(&g_uart_bt_ctrl, (void *)&g_uart_bt_baud_setting);
        if (FSP_SUCCESS != err) return -1;
    } /* Support for BT_UART */
    
    return 0;
}

int serial_transmit(target_uart_t uart,
                    const uint8_t* buf,
                    uint32_t len)
{
    if (uart == (target_uart_t) (BT_UART_INSTANCE))
    {
        g_uart_bt_tx_event_done = 0;
        R_SCI_UART_Write(&g_uart_bt_ctrl, buf, len);
        while (!g_uart_bt_tx_event_done) {}
    }
    
    return 0;
}

int serial_register_dma_receive(target_uart_t uart,
                                uart_rx_handler_t handle)
{
    if (uart == (target_uart_t) (BT_UART_INSTANCE))
    {
        rx_handle = handle;
    }
    
    return 0;
}
