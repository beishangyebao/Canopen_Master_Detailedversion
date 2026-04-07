#include "can_utils.h"

#include "delay.h"
#include "can.h"
#include "canfestival_master.h"
#include <stdio.h>
#include <string.h>


void can_utils_put_u16_le(uint8_t *d, uint16_t v)
{
    d[0] = (uint8_t)(v & 0xFF);
    d[1] = (uint8_t)((v >> 8) & 0xFF);
}

void can_utils_put_u32_le(uint8_t *d, uint32_t v)
{
    d[0] = (uint8_t)(v & 0xFF);
    d[1] = (uint8_t)((v >> 8) & 0xFF);
    d[2] = (uint8_t)((v >> 16) & 0xFF);
    d[3] = (uint8_t)((v >> 24) & 0xFF);
}

int can_utils_send_ext(UNS32 cob_id, const uint8_t *data, uint8_t len)
{
    Message msg;

    if (len > 8) {
        len = 8;
    }

    msg.cob_id = (UNS16)(cob_id & 0x7FF);
    msg.rtr = NOT_A_REQUEST;
    msg.len = len;
    memcpy(msg.data, data, len);
    if (canSend(Master_Data.canHandle, &msg) != 0) {
        return -1;
    }
    return 0;
}


void sendNMT(uint8_t node_id, uint8_t command)
{
    UNS8 ret = masterSendNMTstateChange(&Master_Data, node_id, command);

    if (ret == 0) {
        printf("[NMT] Sent -> Cmd=0x%02X Node=%u\r\n", command, node_id);
    } else {
        printf("[NMT] send failed, ret=%u (Cmd=0x%02X Node=%u)\r\n", ret, command, node_id);
    }
}

int canopen_send_sdo(uint8_t node_id, uint16_t index, uint8_t subindex,
                     uint8_t data_type, uint32_t data, uint8_t data_size)
{
    uint8_t sdo_data[4] = {0};
    UNS8 res;
    UNS32 abort_code = 0;
    UNS32 timer_cnt = 0;

    memcpy(sdo_data, &data, data_size);

    closeSDOtransfer(&Master_Data, node_id, SDO_CLIENT);

    res = writeNetworkDict(&Master_Data, node_id, index, subindex,
                           data_size, data_type, sdo_data, 0);

    if (res != 0) {
        printf("[SDO] Write Request Failed: %u\r\n", res);
        return -1;
    }

    while (getWriteResultNetworkDict(&Master_Data, node_id, &abort_code) == SDO_DOWNLOAD_IN_PROGRESS) {
        delay_ms(2);
        timer_cnt += 2;
        if (timer_cnt > SDO_TIMEOUT_MS) {
            closeSDOtransfer(&Master_Data, node_id, SDO_CLIENT);
            printf("[SDO] Write Timeout: Node %d Idx 0x%04X\r\n", node_id, index);
            return -3;
        }
    }

    closeSDOtransfer(&Master_Data, node_id, SDO_CLIENT);

    if (abort_code != 0) {
        printf("[SDO] Write Abort: 0x%lX\r\n", abort_code);
        return -2;
    }

    return 0;
}

void canopen_read_sdo_print(uint8_t node_id, uint16_t index, uint8_t subindex)
{
    uint8_t buf[8];
    UNS32 size = sizeof(buf);
    UNS32 abort_code = 0;
    UNS32 timer_cnt = 0;
    UNS32 i;
    unsigned long long val = 0;

    closeSDOtransfer(&Master_Data, node_id, SDO_CLIENT);

    if (readNetworkDict(&Master_Data, node_id, index, subindex, 0, NULL) != 0) {
        printf("Read Req Fail\r\n");
        return;
    }

    while (getReadResultNetworkDict(&Master_Data, node_id, buf, &size, &abort_code) == SDO_UPLOAD_IN_PROGRESS) {
        delay_ms(2);
        timer_cnt += 2;
        if (timer_cnt > SDO_TIMEOUT_MS) {
            closeSDOtransfer(&Master_Data, node_id, SDO_CLIENT);
            printf("Read Timeout\r\n");
            return;
        }
    }

    closeSDOtransfer(&Master_Data, node_id, SDO_CLIENT);

    if (abort_code != 0) {
        printf("Read Abort: 0x%lX\r\n", abort_code);
    } else {
        for (i = 0; i < size && i < 8; ++i) {
            val |= ((unsigned long long)buf[i]) << (8 * i);
        }
        printf("Val: 0x%llX (size=%lu)\r\n", val, (unsigned long)size);
    }
}
