#include "arm_control_app.h"
#include "mydefine.h"

static uint16_t g_arm_target_us[ARM_SERVO_COUNT];
static uint16_t g_arm_current_us[ARM_SERVO_COUNT];
static uint16_t g_arm_min_us[ARM_SERVO_COUNT];
static uint16_t g_arm_max_us[ARM_SERVO_COUNT];
static arm_control_source_t g_arm_last_source[ARM_SERVO_COUNT];
static bool g_arm_output_dirty[ARM_SERVO_COUNT];
static bool g_arm_ready = false;

static bool arm_control_channel_is_valid(uint8_t channel)
{
    return (channel < ARM_SERVO_COUNT);
}

static uint16_t arm_control_clamp_us(uint8_t channel, uint16_t pulse_us)
{
    if (pulse_us < g_arm_min_us[channel])
    {
        return g_arm_min_us[channel];
    }

    if (pulse_us > g_arm_max_us[channel])
    {
        return g_arm_max_us[channel];
    }

    return pulse_us;
}

fsp_err_t arm_control_init(void)
{
    fsp_err_t err;

    for (uint8_t i = 0; i < ARM_SERVO_COUNT; i++)
    {
        g_arm_min_us[i] = PCA9685_SERVO_MIN_US;
        g_arm_max_us[i] = PCA9685_SERVO_MAX_US;
        g_arm_target_us[i] = PCA9685_SERVO_MID_US;
        g_arm_current_us[i] = PCA9685_SERVO_MID_US;
        g_arm_last_source[i] = ARM_CONTROL_SOURCE_NONE;
        g_arm_output_dirty[i] = false;
    }

    for (uint8_t i = 0; i < ARM_SERVO_COUNT; i++)
    {
        err = pca9685_set_servo_us(i, g_arm_target_us[i]);
        if (FSP_SUCCESS != err)
        {
            g_arm_ready = false;
            return err;
        }
    }

    g_arm_ready = true;
    return FSP_SUCCESS;
}

fsp_err_t arm_control_set_target_us(uint8_t channel, uint16_t pulse_us, arm_control_source_t source)
{
    if (!arm_control_channel_is_valid(channel))
    {
        return FSP_ERR_INVALID_ARGUMENT;
    }

    if (!g_arm_ready)
    {
        return FSP_ERR_NOT_OPEN;
    }

    g_arm_target_us[channel] = arm_control_clamp_us(channel, pulse_us);
    g_arm_last_source[channel] = source;
    g_arm_output_dirty[channel] = true;

    return FSP_SUCCESS;
}

uint16_t arm_control_get_target_us(uint8_t channel)
{
    if (!arm_control_channel_is_valid(channel))
    {
        return 0;
    }

    return g_arm_target_us[channel];
}

uint16_t arm_control_get_current_us(uint8_t channel)
{
    if (!arm_control_channel_is_valid(channel))
    {
        return 0;
    }

    return g_arm_current_us[channel];
}

uint16_t arm_control_get_min_us(uint8_t channel)
{
    if (!arm_control_channel_is_valid(channel))
    {
        return 0;
    }

    return g_arm_min_us[channel];
}

uint16_t arm_control_get_max_us(uint8_t channel)
{
    if (!arm_control_channel_is_valid(channel))
    {
        return 0;
    }

    return g_arm_max_us[channel];
}

arm_control_source_t arm_control_get_last_source(uint8_t channel)
{
    if (!arm_control_channel_is_valid(channel))
    {
        return ARM_CONTROL_SOURCE_NONE;
    }

    return g_arm_last_source[channel];
}

bool arm_control_is_ready(void)
{
    return g_arm_ready;
}

void arm_control_task(void)
{
    fsp_err_t err;

    if (!g_arm_ready)
    {
        return;
    }

    for (uint8_t i = 0; i < ARM_SERVO_COUNT; i++)
    {
        if (!g_arm_output_dirty[i])
        {
            continue;
        }

        err = pca9685_set_servo_us(i, g_arm_target_us[i]);
        if (FSP_SUCCESS == err)
        {
            g_arm_current_us[i] = g_arm_target_us[i];
            g_arm_output_dirty[i] = false;
        }
    }
}
