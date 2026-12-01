#define CMD_HD_WRBUF_REG    0x01
#define CMD_HD_RDBUF_REG    0x02
#define CMD_HD_WRDMA_REG    0x03
#define CMD_HD_RDDMA_REG    0x04
#define CMD_HD_WR_END_REG   0x07
#define CMD_HD_INT0_REG     0x08
#define WRBUF_START_ADDR    0x0
#define RDBUF_START_ADDR    0x4

typedef struct
{
    uint8_t direct : 8;
    uint8_t seq_num : 8;
    uint32_t transmit_len : 16;
} spi_recv_opt_t;

typedef enum
{
    SPI_NULL = 0,
    SPI_READ,  // slave -> master
    SPI_WRITE, // maste -> slave
} spi_mode_t;

void uart_hw_init(void);
void Send_data(uint8_t *data, uint16_t size_data);
void Proc_Data(void);
int spi_init(void);