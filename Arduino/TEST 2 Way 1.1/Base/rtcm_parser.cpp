#include "rtcm_parser.h"
#include <string.h>

static uint8_t rtcm_buffer[UART_RX_BUFFER_SIZE];
static uint16_t rtcm_len = 0;

void RTCM_Init()
{
    rtcm_len = 0;
}

void RTCM_Process(const uint8_t *data, uint16_t length)
{
    if (length > UART_RX_BUFFER_SIZE - rtcm_len)
        length = UART_RX_BUFFER_SIZE - rtcm_len;

    memcpy(&rtcm_buffer[rtcm_len], data, length);
    rtcm_len += length;
}

bool RTCM_GetPacket(uint8_t *out, uint16_t *out_len)
{
    uint16_t i = 0;

    while (rtcm_len - i >= 3)
    {
        if (rtcm_buffer[i] != 0xD3)
        {
            i++;
            continue;
        }

        uint16_t payload_len = ((rtcm_buffer[i+1] & 0x03) << 8) | rtcm_buffer[i+2];
        uint16_t packet_len = 3 + payload_len + 3;

        if (rtcm_len - i < packet_len)
            break;

        memcpy(out, &rtcm_buffer[i], packet_len);
        *out_len = packet_len;

        uint16_t remain = rtcm_len - (i + packet_len);
        memmove(rtcm_buffer, &rtcm_buffer[i + packet_len], remain);
        rtcm_len = remain;

        return true;
    }

    if (i > 0 && i < rtcm_len)
    {
        memmove(rtcm_buffer, &rtcm_buffer[i], rtcm_len - i);
        rtcm_len -= i;
    }
    else if (i >= rtcm_len)
    {
        rtcm_len = 0;
    }

    return false;
}
