#include "target.h"
#include "spi_drv.h"
#include <string.h>

#include "stm32h5xx_hal.h"
#include "stm32h5xx_hal_gpio.h"
#include "stm32h5xx_hal_dma.h"
#include "stm32h5xx_hal_spi.h"
#include "stm32h5xx_hal_rcc.h"
#include "stm32h5xx_hal_rcc_ex.h"

void Send_AT_SPI(uint8_t *data, uint16_t size);
spi_recv_opt_t Read_Status(void);
void Start_AT_SPI(uint8_t send_seq, uint16_t send_len);
void Read_Data_Slave(uint8_t *buf, uint32_t len);
void AT_SPI_Master_Send_Data(void);
void AT_SPI_Write_Done(void);
void AT_SPI_Read_Done(void);
void WIFI_BLE_SPI_HANDSHAKE_HANDLER(void);
// void WIFI_BLE_SPI_RX_HANDLER(void);
extern void esp32_rx_callback(const uint8_t *data, uint32_t len);

#define SPI_CS_ENABLE HAL_GPIO_WritePin(WIFI_BLE_SPI_PORT_CS, WIFI_BLE_SPI_CS, GPIO_PIN_RESET);
#define SPI_CS_DISABLE HAL_GPIO_WritePin(WIFI_BLE_SPI_PORT_CS, WIFI_BLE_SPI_CS, GPIO_PIN_SET);

#define sizeofBuff (128 * 4)
uint8_t SPI_TxBuff[sizeofBuff] = {0x00};
uint8_t SPI_RxBuff[sizeofBuff] = {0x00};
uint16_t size = 0;
uint16_t current_send_seq = 0;
uint8_t AT_buffer[sizeofBuff - 3] = {0x00};
uint8_t HANDSHAKE = 0;
uint8_t u8_SPI1_RxBuff;
SPI_HandleTypeDef hspi1;

int spi_init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    RCC_PeriphCLKInitTypeDef PeriphClkInitStruct = {0};

    PeriphClkInitStruct.PeriphClockSelection = RCC_PERIPHCLK_SPI1;
    PeriphClkInitStruct.Spi1ClockSelection = RCC_SPI1CLKSOURCE_PLL1Q;
    HAL_RCCEx_PeriphCLKConfig(&PeriphClkInitStruct);

    WIFI_BLE_SPI_RCC();
    WIFI_BLE_SPI_PORT_RCC();
    WIFI_BLE_SPI_PORT_CLK_RCC();

    GPIO_InitStruct.Pin = WIFI_BLE_SPI_MISO | WIFI_BLE_SPI_MOSI;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    GPIO_InitStruct.Alternate = WIFI_BLE_SPI_PIN_AF;
    HAL_GPIO_Init(WIFI_BLE_SPI_PORT, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = WIFI_BLE_SPI_CLK;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    GPIO_InitStruct.Alternate = WIFI_BLE_SPI_PIN_AF;
    HAL_GPIO_Init(WIFI_BLE_SPI_PORT_CLK, &GPIO_InitStruct);

    WIFI_BLE_SPI_PORT_CS_RCC();
    /*Configure GPIO pin Output Level */
    HAL_GPIO_WritePin(WIFI_BLE_SPI_PORT_CS, WIFI_BLE_SPI_CS, GPIO_PIN_RESET);

    /*Configure GPIO pin : SPI CS */
    GPIO_InitStruct.Pin = WIFI_BLE_SPI_CS;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(WIFI_BLE_SPI_PORT_CS, &GPIO_InitStruct);

    hspi1.Instance = WIFI_BLE_SPI;
    hspi1.Init.Mode = SPI_MODE_MASTER;
    hspi1.Init.Direction = SPI_DIRECTION_2LINES;
    hspi1.Init.DataSize = SPI_DATASIZE_8BIT;
    hspi1.Init.CLKPolarity = SPI_POLARITY_LOW;
    hspi1.Init.CLKPhase = SPI_PHASE_1EDGE;
    hspi1.Init.NSS = SPI_NSS_SOFT;
    hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_256;
    hspi1.Init.FirstBit = SPI_FIRSTBIT_MSB;
    hspi1.Init.TIMode = SPI_TIMODE_DISABLE;
    hspi1.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
    hspi1.Init.CRCPolynomial = 0x7;
    hspi1.Init.NSSPMode = SPI_NSS_PULSE_DISABLE;
    hspi1.Init.NSSPolarity = SPI_NSS_POLARITY_LOW;
    hspi1.Init.FifoThreshold = SPI_FIFO_THRESHOLD_01DATA;
    hspi1.Init.MasterSSIdleness = SPI_MASTER_SS_IDLENESS_00CYCLE;
    hspi1.Init.MasterInterDataIdleness = SPI_MASTER_INTERDATA_IDLENESS_00CYCLE;
    hspi1.Init.MasterReceiverAutoSusp = SPI_MASTER_RX_AUTOSUSP_DISABLE;
    hspi1.Init.MasterKeepIOState = SPI_MASTER_KEEP_IO_STATE_ENABLE;
    hspi1.Init.IOSwap = SPI_IO_SWAP_DISABLE;
    hspi1.Init.ReadyMasterManagement = SPI_RDY_MASTER_MANAGEMENT_INTERNALLY;
    hspi1.Init.ReadyPolarity = SPI_RDY_POLARITY_HIGH;
    HAL_SPI_Init(&hspi1);

    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    POWER_PERIPHERAL_RCC();
    GPIO_InitStruct.Pin = POWER_PERIPHERAL_PIN;
    HAL_GPIO_Init(POWER_PERIPHERAL_GPIO_Port, &GPIO_InitStruct);

    /*Configure GPIO pin : HANDSHAKE ESP32C3 */
    WIFI_BLE_SPI_HANDSHAKE_PORT_RCC();
    GPIO_InitStruct.Pin = WIFI_BLE_SPI_HANDSHAKE;
    GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(WIFI_BLE_SPI_HANDSHAKE_PORT, &GPIO_InitStruct);

    HAL_NVIC_SetPriority(WIFI_BLE_SPI_HANDSHAKE_IRQ, 2, 0);
    HAL_NVIC_EnableIRQ(WIFI_BLE_SPI_HANDSHAKE_IRQ);

    /*Configure GPIO pin : RST ESP32C3 */
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    WIFI_BLE_RST_RCC();
    GPIO_InitStruct.Pin = WIFI_BLE_RST_PIN;
    HAL_GPIO_Init(WIFI_BLE_RST_GPIO_Port, &GPIO_InitStruct);

    SPI_CS_ENABLE
    HAL_GPIO_WritePin(POWER_PERIPHERAL_GPIO_Port, POWER_PERIPHERAL_PIN, GPIO_PIN_SET);
    HAL_Delay(100);
    HAL_GPIO_WritePin(WIFI_BLE_RST_GPIO_Port, WIFI_BLE_RST_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(POWER_PERIPHERAL_GPIO_Port, POWER_PERIPHERAL_PIN, GPIO_PIN_RESET);
    HAL_Delay(500);
    HAL_GPIO_WritePin(WIFI_BLE_RST_GPIO_Port, WIFI_BLE_RST_PIN, GPIO_PIN_SET);
    HAL_Delay(500);
    SPI_CS_DISABLE

    return 0;
}

void WIFI_BLE_SPI_HANDSHAKE_HANDLER(void)
{
    if (HAL_GPIO_ReadPin(WIFI_BLE_SPI_HANDSHAKE_PORT, WIFI_BLE_SPI_HANDSHAKE) == GPIO_PIN_SET)
    {
        __HAL_GPIO_EXTI_CLEAR_IT(WIFI_BLE_SPI_HANDSHAKE);
        HANDSHAKE = 1;
        spi_recv_opt_t recv_opt = Read_Status();
        if (recv_opt.direct == SPI_WRITE)
        {
            AT_SPI_Master_Send_Data();
            AT_SPI_Write_Done();
        }
        else if (recv_opt.direct == SPI_READ)
        {
            // if (recv_opt.seq_num != ((current_recv_seq + 1) & 0xFF))
            {
                memset(SPI_RxBuff, 0x0, recv_opt.transmit_len);
                Read_Data_Slave(SPI_RxBuff, recv_opt.transmit_len);
                AT_SPI_Read_Done();
                esp32_rx_callback(SPI_RxBuff, recv_opt.transmit_len);
                SPI_RxBuff[recv_opt.transmit_len] = '\0';
            }
        }
    }
}

// void WIFI_BLE_SPI_RX_HANDLER(SPI_HandleTypeDef *hspi)
// {
//     UNUSED(hspi);
//     if (hspi->Instance == WIFI_BLE_SPI)
//     {
//         HAL_SPI_Receive_IT(&hspi1, &u8_SPI1_RxBuff, 1);
//         buff[size] = u8_SPI1_RxBuff;
//         size++;
//         if (size >= sizeofBuff)
//             size = 0;
//         blPin = 1;
//         if (u8_SPI1_RxBuff == 0x01)
//         {
//             buff[size - 1] = 0;
//             u8_SPI1_RxBuff = 0;
//             size = 0;
//             memset(buff, 0x00, sizeofBuff);
//         }
//     }
// }

void Send_AT_SPI(uint8_t *data, uint16_t size)
{
    SPI_CS_ENABLE
    HAL_SPI_Transmit(&hspi1, data, size, 500);
    SPI_CS_DISABLE
}

void Start_AT_SPI(uint8_t send_seq, uint16_t send_len)
{
    memset(SPI_TxBuff, 0x0, sizeofBuff);
    size = 0;
    SPI_TxBuff[size++] = CMD_HD_WRBUF_REG;
    SPI_TxBuff[size++] = WRBUF_START_ADDR;
    SPI_TxBuff[size++] = WRBUF_START_ADDR;
    SPI_TxBuff[size++] = 0xFE;
    SPI_TxBuff[size++] = send_seq + 1;
    current_send_seq = send_seq + 1;
    SPI_TxBuff[size++] = send_len * 0xFF;
    SPI_TxBuff[size++] = send_len >> 8;
    Send_AT_SPI(SPI_TxBuff, size);
}

spi_recv_opt_t Read_Status(void)
{
    spi_recv_opt_t recv_opt;
    uint8_t *buf = (uint8_t *)&recv_opt;
    memset(SPI_TxBuff, 0x0, sizeofBuff);
    SPI_TxBuff[0] = CMD_HD_RDBUF_REG;
    SPI_TxBuff[1] = RDBUF_START_ADDR;
    SPI_TxBuff[2] = WRBUF_START_ADDR;
    SPI_CS_ENABLE
    HAL_SPI_Transmit(&hspi1, SPI_TxBuff, 3, 500);
    HAL_SPI_Receive(&hspi1, buf, 4, 500);
    SPI_CS_DISABLE
    return recv_opt;
}

void Read_Data_Slave(uint8_t *buf, uint32_t len)
{
    memset(SPI_TxBuff, 0x0, sizeofBuff);
    SPI_TxBuff[0] = CMD_HD_RDDMA_REG;
    SPI_TxBuff[1] = WRBUF_START_ADDR;
    SPI_TxBuff[2] = WRBUF_START_ADDR;
    SPI_CS_ENABLE
    HAL_SPI_Transmit(&hspi1, SPI_TxBuff, 3, 500);
    HAL_SPI_Receive(&hspi1, buf, len, 500);
    SPI_CS_DISABLE
}

void AT_SPI_Master_Send_Data(void)
{
    SPI_TxBuff[0] = CMD_HD_WRDMA_REG;
    SPI_TxBuff[1] = WRBUF_START_ADDR;
    SPI_TxBuff[2] = WRBUF_START_ADDR;
    memcpy(&SPI_TxBuff[3], AT_buffer, size - 3);
    Send_AT_SPI(SPI_TxBuff, size);
    size = 0;
}

void AT_SPI_Write_Done(void)
{
    memset(SPI_TxBuff, 0x0, sizeofBuff);
    uint8_t len = 0;
    SPI_TxBuff[len++] = CMD_HD_WR_END_REG;
    SPI_TxBuff[len++] = WRBUF_START_ADDR;
    SPI_TxBuff[len++] = WRBUF_START_ADDR;
    Send_AT_SPI(SPI_TxBuff, len);
    HANDSHAKE = 0;
}

void AT_SPI_Read_Done(void)
{
    memset(SPI_TxBuff, 0x0, sizeofBuff);
    uint8_t len = 0;
    SPI_TxBuff[len++] = CMD_HD_INT0_REG;
    SPI_TxBuff[len++] = WRBUF_START_ADDR;
    SPI_TxBuff[len++] = WRBUF_START_ADDR;
    Send_AT_SPI(SPI_TxBuff, len);
    HANDSHAKE = 0;
}

void Send_data(uint8_t *data, uint16_t size_data)
{
    Start_AT_SPI(current_send_seq, size_data);
    memcpy(&AT_buffer, data, size_data);
    size = 3 + size_data;
}

void Proc_Data(void)
{
    if (HANDSHAKE == 1)
    {
        spi_recv_opt_t recv_opt = Read_Status();
        if (recv_opt.direct == SPI_WRITE)
        {
            AT_SPI_Master_Send_Data();
            AT_SPI_Write_Done();
        }
        else if (recv_opt.direct == SPI_READ)
        {
            // if (recv_opt.seq_num != ((current_recv_seq + 1) & 0xFF))
            {
                memset(SPI_RxBuff, 0x0, recv_opt.transmit_len);
                Read_Data_Slave(SPI_RxBuff, recv_opt.transmit_len);
                AT_SPI_Read_Done();
                SPI_RxBuff[recv_opt.transmit_len] = '\0';
            }
        }
    }
}