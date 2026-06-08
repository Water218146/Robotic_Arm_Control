#include "hmi_uart_app.h"
#include "mydefine.h"

#define HMI_UART_RX_BUFFER_SIZE    (128U)
#define HMI_UART_FRAME_BUFFER_SIZE (128U)
#define HMI_UART_TX_BUFFER_SIZE    (128U)
#define HMI_UART_TX_TIMEOUT_MS     (100U)
#define HMI_UART_SENDME_DELAY_MS   (500U)
#define HMI_UART_FRAME_HEADER      (0xA5U)
#define HMI_UART_CMD_SERVO_US      (0x01U)
#define HMI_UART_SERVO_FRAME_LEN   (8U)

static struct rt_ringbuffer g_hmi_uart_rx_rb;
static uint8_t g_hmi_uart_rx_pool[HMI_UART_RX_BUFFER_SIZE];
static volatile bool g_hmi_uart_tx_done = false;
static volatile uint32_t g_hmi_uart_rx_overflows = 0;
static volatile uint32_t g_hmi_uart_rx_errors = 0;
static uint8_t g_hmi_uart_frame_buffer[HMI_UART_FRAME_BUFFER_SIZE];
static uint16_t g_hmi_uart_frame_len = 0;
static bool g_hmi_uart_frame_overflow = false;
static uint32_t g_hmi_uart_init_tick = 0;
static bool g_hmi_uart_sendme_sent = false;
static bool g_hmi_uart_ready = false;

static void hmi_uart_frame_reset(void)
{
    g_hmi_uart_frame_len = 0;
    g_hmi_uart_frame_overflow = false;
}

static bool hmi_uart_frame_has_tail(void)
{
    if (g_hmi_uart_frame_len < 3U)
    {
        return false;
    }

    return ((0xFFU == g_hmi_uart_frame_buffer[g_hmi_uart_frame_len - 1U]) &&
            (0xFFU == g_hmi_uart_frame_buffer[g_hmi_uart_frame_len - 2U]) &&
            (0xFFU == g_hmi_uart_frame_buffer[g_hmi_uart_frame_len - 3U]));
}

static void hmi_uart_frame_handle(void)
{
    uint8_t channel;
    uint16_t pulse_us;
    fsp_err_t err;

    if (HMI_UART_SERVO_FRAME_LEN != g_hmi_uart_frame_len)
    {
        return;
    }

    if ((HMI_UART_FRAME_HEADER != g_hmi_uart_frame_buffer[0]) ||
        (HMI_UART_CMD_SERVO_US != g_hmi_uart_frame_buffer[1]))
    {
        return;
    }

    channel = g_hmi_uart_frame_buffer[2];
    pulse_us = (uint16_t)g_hmi_uart_frame_buffer[3] |
               (uint16_t)((uint16_t)g_hmi_uart_frame_buffer[4] << 8U);

    err = arm_control_set_target_us(channel, pulse_us, ARM_CONTROL_SOURCE_HMI);
    if (FSP_SUCCESS == err)
    {
        pulse_us = arm_control_get_target_us(channel);
        my_printf(&g_debug_uart,
                  "HMI SERVO ch=%u us=%u\r\n",
                  (unsigned int)channel,
                  (unsigned int)pulse_us);
    }
    else
    {
        my_printf(&g_debug_uart,
                  "HMI SERVO ERR ch=%u us=%u err=%d\r\n",
                  (unsigned int)channel,
                  (unsigned int)pulse_us,
                  err);
    }
}

static void hmi_uart_frame_print(void)
{
    if (g_hmi_uart_frame_overflow)
    {
        my_printf(&g_debug_uart, "HMI RX FRAME OVERFLOW\r\n");
        hmi_uart_frame_reset();
        return;
    }

    my_printf(&g_debug_uart, "HMI RX(%u):", (unsigned int)g_hmi_uart_frame_len);
    for (uint16_t i = 0; i < g_hmi_uart_frame_len; i++)
    {
        my_printf(&g_debug_uart, " %02X", (unsigned int)g_hmi_uart_frame_buffer[i]);
    }
    my_printf(&g_debug_uart, "\r\n");

    hmi_uart_frame_handle();
    hmi_uart_frame_reset();
}

static fsp_err_t hmi_uart_write_bytes(const uint8_t *p_data, uint32_t len)
{
    fsp_err_t err;
    uint32_t start_tick;

    if ((NULL == p_data) || (0U == len))
    {
        return FSP_ERR_INVALID_ARGUMENT;
    }

    if (!g_hmi_uart_ready)
    {
        return FSP_ERR_NOT_OPEN;
    }

    g_hmi_uart_tx_done = false;
    err = g_hmi_uart.p_api->write(g_hmi_uart.p_ctrl, p_data, len);
    if (FSP_SUCCESS != err)
    {
        return err;
    }

    start_tick = g_tick;
    while (!g_hmi_uart_tx_done)
    {
        if ((uint32_t)(g_tick - start_tick) > HMI_UART_TX_TIMEOUT_MS)
        {
            return FSP_ERR_TIMEOUT;
        }
    }

    return FSP_SUCCESS;
}

fsp_err_t hmi_uart_init(void)
{
    fsp_err_t err;

    rt_ringbuffer_init(&g_hmi_uart_rx_rb,
                       g_hmi_uart_rx_pool,
                       (rt_int16_t)sizeof(g_hmi_uart_rx_pool));

    g_hmi_uart_tx_done = false;
    g_hmi_uart_rx_overflows = 0;
    g_hmi_uart_rx_errors = 0;
    g_hmi_uart_init_tick = g_tick;
    g_hmi_uart_sendme_sent = false;
    g_hmi_uart_ready = false;
    hmi_uart_frame_reset();

    err = g_hmi_uart.p_api->open(g_hmi_uart.p_ctrl, g_hmi_uart.p_cfg);
    if (FSP_SUCCESS == err)
    {
        g_hmi_uart_ready = true;
    }

    return err;
}

void hmi_uart_callback(uart_callback_args_t *p_args)
{
    if (UART_EVENT_TX_COMPLETE == p_args->event)
    {
        g_hmi_uart_tx_done = true;
    }
    else if (UART_EVENT_RX_CHAR == p_args->event)
    {
        uint8_t rx_data = (uint8_t)p_args->data;

        if (0 == rt_ringbuffer_putchar(&g_hmi_uart_rx_rb, rx_data))
        {
            g_hmi_uart_rx_overflows++;
        }
    }
    else if ((UART_EVENT_ERR_PARITY == p_args->event) ||
             (UART_EVENT_ERR_FRAMING == p_args->event) ||
             (UART_EVENT_ERR_OVERFLOW == p_args->event) ||
             (UART_EVENT_BREAK_DETECT == p_args->event))
    {
        g_hmi_uart_rx_errors++;
    }
    else
    {
        /* Other UART events are not needed for the first HMI test. */
    }
}

fsp_err_t hmi_uart_write_cmd(const char *p_cmd)
{
    uint8_t tx_buf[HMI_UART_TX_BUFFER_SIZE];
    uint32_t len;

    if (NULL == p_cmd)
    {
        return FSP_ERR_INVALID_ARGUMENT;
    }

    len = (uint32_t)strlen(p_cmd);
    if ((0U == len) || ((len + 3U) > HMI_UART_TX_BUFFER_SIZE))
    {
        return FSP_ERR_INVALID_ARGUMENT;
    }

    memcpy(tx_buf, p_cmd, len);
    tx_buf[len] = 0xFFU;
    tx_buf[len + 1U] = 0xFFU;
    tx_buf[len + 2U] = 0xFFU;

    return hmi_uart_write_bytes(tx_buf, len + 3U);
}

bool hmi_uart_get_char(uint8_t *p_ch)
{
    if (NULL == p_ch)
    {
        return false;
    }

    return (1 == rt_ringbuffer_getchar(&g_hmi_uart_rx_rb, p_ch));
}

uint32_t hmi_uart_available(void)
{
    return (uint32_t)rt_ringbuffer_data_len(&g_hmi_uart_rx_rb);
}

uint32_t hmi_uart_get_rx_overflows(void)
{
    return g_hmi_uart_rx_overflows;
}

uint32_t hmi_uart_get_rx_errors(void)
{
    return g_hmi_uart_rx_errors;
}

void hmi_uart_task(void)
{
    uint8_t ch;
    fsp_err_t err;

    if (!g_hmi_uart_ready)
    {
        return;
    }

    if (!g_hmi_uart_sendme_sent &&
        ((uint32_t)(g_tick - g_hmi_uart_init_tick) >= HMI_UART_SENDME_DELAY_MS))
    {
        g_hmi_uart_sendme_sent = true;
        err = hmi_uart_write_cmd("sendme");
        my_printf(&g_debug_uart, "HMI TX: sendme err=%d\r\n", err);
    }

    while (hmi_uart_get_char(&ch))
    {
        if (g_hmi_uart_frame_len < HMI_UART_FRAME_BUFFER_SIZE)
        {
            g_hmi_uart_frame_buffer[g_hmi_uart_frame_len] = ch;
            g_hmi_uart_frame_len++;
        }
        else
        {
            g_hmi_uart_frame_overflow = true;
        }

        if (g_hmi_uart_frame_overflow || hmi_uart_frame_has_tail())
        {
            hmi_uart_frame_print();
        }
    }
}
