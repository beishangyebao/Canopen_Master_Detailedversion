#include "can_log.h"

#include <stdio.h>

#define ID_FILTER_MAX 16

static uint8_t g_log_enable = 1;
static uint16_t g_log_only_cob = 0;
static uint8_t g_log_class_enable[LOG_CLASS_MAX] = {
    0,
    1,
    1,
    1,
    1,
    1,
    0,
    1,
    1
};

static uint16_t g_log_id_blk[ID_FILTER_MAX];
static uint8_t g_log_id_blk_n = 0;

static LogClass classify_cob(uint16_t cob)
{
    if ((cob & 0x780) == 0x700) {
        return LOG_HB;
    }

    if ((cob & 0x780) == 0x180 ||
        (cob & 0x780) == 0x280 ||
        (cob & 0x780) == 0x380 ||
        (cob & 0x780) == 0x480) {
        return LOG_TPDO;
    }

    if ((cob & 0x780) == 0x200 ||
        (cob & 0x780) == 0x300 ||
        (cob & 0x780) == 0x400 ||
        (cob & 0x780) == 0x500) {
        return LOG_RPDO;
    }

    if ((cob & 0x780) == 0x580) {
        return LOG_SDO_RX;
    }
    if ((cob & 0x780) == 0x600) {
        return LOG_SDO_TX;
    }

    if (cob == 0x000) {
        return LOG_NMT;
    }

    if (cob == 0x080) {
        return LOG_SYNC;
    }

    if ((cob & 0x780) == 0x080 && cob != 0x080) {
        return LOG_EMCY;
    }

    return LOG_OTHER;
}

static const char *logclass_name(LogClass c)
{
    switch (c) {
        case LOG_HB:     return "HB";
        case LOG_TPDO:   return "TPDO";
        case LOG_RPDO:   return "RPDO";
        case LOG_SDO_RX: return "SDO-RX";
        case LOG_SDO_TX: return "SDO-TX";
        case LOG_NMT:    return "NMT";
        case LOG_SYNC:   return "SYNC";
        case LOG_EMCY:   return "EMCY";
        default:         return "OTHER";
    }
}

static int idblk_find(uint16_t cob)
{
    uint8_t i;

    for (i = 0; i < g_log_id_blk_n; i++) {
        if (g_log_id_blk[i] == cob) {
            return (int)i;
        }
    }
    return -1;
}

static uint8_t idblk_hit(uint16_t cob)
{
    return (idblk_find(cob) >= 0);
}

void canlog_enable(uint8_t en)
{
    if (en == 0) {
        g_log_enable = 0;
    } else {
        g_log_enable = 1;
    }
}

void canlog_only_set(uint16_t cob)
{
    g_log_only_cob = cob;
}

void canlog_class_enable(LogClass cls, uint8_t en)
{
    if (cls >= LOG_CLASS_MAX) {
        return;
    }

    if (en == 0) {
        g_log_class_enable[cls] = 0;
    } else {
        g_log_class_enable[cls] = 1;
    }
}

void canlog_blk_add(uint16_t cob)
{
    if (idblk_find(cob) == 1) {
        return;
    }

    if (g_log_id_blk_n < ID_FILTER_MAX) {
        g_log_id_blk[g_log_id_blk_n] = cob;
        g_log_id_blk_n += 1;
    }
}

void canlog_blk_del(uint16_t cob)
{
    int idx = idblk_find(cob);
    uint8_t i;

    if (idx < 0) {
        return;
    }

    for (i = (uint8_t)idx; i + 1 < g_log_id_blk_n; i++) {
        g_log_id_blk[i] = g_log_id_blk[i + 1];
    }

    g_log_id_blk_n--;
}

void canlog_status_print(void)
{
    uint8_t i;

    printf("=== CANLOG STATUS ===\r\n");
    printf("enable=%u\r\n", (unsigned)g_log_enable);
    printf("only=0x%03X\r\n", (unsigned)g_log_only_cob);

    printf("class: HB=%u TPDO=%u RPDO=%u SDO_RX=%u SDO_TX=%u NMT=%u SYNC=%u EMCY=%u OTHER=%u\r\n",
           g_log_class_enable[LOG_HB],
           g_log_class_enable[LOG_TPDO],
           g_log_class_enable[LOG_RPDO],
           g_log_class_enable[LOG_SDO_RX],
           g_log_class_enable[LOG_SDO_TX],
           g_log_class_enable[LOG_NMT],
           g_log_class_enable[LOG_SYNC],
           g_log_class_enable[LOG_EMCY],
           g_log_class_enable[LOG_OTHER]);

    printf("blk list (%u/%u): \r\n", (unsigned)g_log_id_blk_n, (unsigned)ID_FILTER_MAX);

    for (i = 0; i < g_log_id_blk_n; i++) {
        printf("0x%03X ", (unsigned)g_log_id_blk[i]);
    }
}

static uint8_t canlog_should_print(uint16_t cob)
{
    LogClass cls;

    if (g_log_enable == 0) {
        return 0;
    }

    if (g_log_only_cob && cob != g_log_only_cob) {
        return 0;
    }

    if (idblk_hit(cob) != 0) {
        return 0;
    }

    cls = classify_cob(cob);
    return g_log_class_enable[cls];
}

void canlog_on_rx_frame_print(const Message *m)
{
    uint16_t cob;
    LogClass cls;
    uint8_t i;

    if (m == NULL) {
        return;
    }

    if (m->rtr == 1) {
        return;
    }

    cob = (uint16_t)m->cob_id;
    if (!canlog_should_print(cob)) {
        return;
    }

    cls = classify_cob(cob);

    printf("[RX][%s] COB=0x%03X dlc=%u : \r\n", logclass_name(cls), (unsigned)cob, (unsigned)m->len);

    for (i = 0; i < m->len; i++) {
        printf("%02X  ", m->data[i]);
    }

    printf("\r\n");
}
