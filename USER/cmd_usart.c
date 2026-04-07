#include "cmd_usart.h"

#include "can_log.h"
#include "can_utils.h"
#include "delay.h"
#include "motion_ctrl.h"
#include <stdio.h>
#include <string.h>

extern UNS16 recv_statusword;
extern INTEGER32 recv_actual_vel;
extern INTEGER32 recv_actual_pos;
extern INTEGER16 recv_actual_torque;

void parse_uart_cmd(char *cmd)
{
    if (strncmp(cmd, "sdor", 4) == 0) {
        uint8_t node;
        uint8_t sub;
        uint16_t index;

        if (sscanf(cmd, "sdor %hhu %hx %hhx", &node, &index, &sub) == 3) {
            canopen_read_sdo_print(node, index, sub);
        } else {
            printf("Err: sdor <node> <idx> <sub>\r\n");
        }
        return;
    } else if (strncmp(cmd, "sdo ", 4) == 0) {
        uint8_t node;
        uint8_t sub;
        uint8_t size;
        uint16_t index;
        uint32_t val;

        if (sscanf(cmd, "sdo %hhu %hx %hhx %hhu %lx", &node, &index, &sub, &size, &val) == 5) {
            uint8_t dtype = (size == 1) ? ODT_U8 : (size == 2) ? ODT_U16 : ODT_U32;
            canopen_send_sdo(node, index, sub, dtype, val, size);
        } else {
            printf("Err: sdo <node> <idx> <sub> <sz> <val>\r\n");
        }
        return;
    } else if (strncmp(cmd, "pdo", 3) == 0) {
        uint8_t node;
        uint8_t pdo_num;
        uint8_t d[8];
        int n;

        n = sscanf(cmd, "pdo %hhu %hhu %hhx %hhx %hhx %hhx %hhx %hhx %hhx %hhx",
                   &node, &pdo_num, &d[0], &d[1], &d[2], &d[3], &d[4], &d[5], &d[6], &d[7]);
        if (n >= 4) {
            printf("用法: pdo <node> <pdo#1-4> <b0> [b1..b7]\r\n");
        }
        return;
    } else if (strncmp(cmd, "nmt", 3) == 0) {
        uint8_t node;
        char action[20];

        if (sscanf(cmd, "nmt %hhu %19s", &node, action) == 2) {
            uint8_t cs;

            if (strcmp(action, "start") == 0) {
                cs = 0x01;
            } else if (strcmp(action, "stop") == 0) {
                cs = 0x02;
            } else if (strcmp(action, "preop") == 0) {
                cs = 0x80;
            } else if (strcmp(action, "reset") == 0) {
                cs = 0x81;
            } else if (strcmp(action, "resetcom") == 0) {
                cs = 0x82;
            } else {
                printf("未知 NMT 命令: %s\r\n", action);
                return;
            }
            sendNMT(node, cs);
        } else {
            printf("用法: nmt <node> <start|stop|preop|reset|resetcom>\r\n");
        }
        return;
    } else if (strncmp(cmd, "pv ", 3) == 0) {
        uint8_t node;
        long spd;

        if (sscanf(cmd, "pv %hhu %ld", &node, &spd) == 2) {
            sendNMT(node, 0x01);
            motion_pv_run(node, (int32_t)spd);
        } else {
            printf("用法: pv <node> <speed>\r\n");
        }
        return;
    } else if (strncmp(cmd, "cv ", 3) == 0) {
        uint8_t node;
        long rpm;

        if (sscanf(cmd, "cv %hhu %ld", &node, &rpm) == 2) {
            motion_cv_set_speed(node, (int32_t)rpm);
        } else {
            printf("用法: cv <node> <rpm>\r\n");
        }
        return;
    } else if (strncmp(cmd, "pp ", 3) == 0) {
        uint8_t node;
        long pos;
        long speed = 0;
        int n = sscanf(cmd, "pp %hhu %ld %ld", &node, &pos, &speed);

        if (n == 3) {
            canopen_send_sdo(node, 0x6081, 0x00, ODT_U32, (uint32_t)speed, 4);
            delay_ms(5);
        }

        sendNMT(node, 0x01);
        motion_pp_init_enable(node);
        motion_pp_move_abs(node, (int32_t)pos);
    } else if (strncmp(cmd, "cp ", 3) == 0) {
        uint8_t node;
        long pos;
        long speed = 0;
        int n = sscanf(cmd, "cp %hhu %ld %ld", &node, &pos, &speed);

        if (n == 3) {
            canopen_send_sdo(node, 0x6081, 0x00, ODT_U32, (uint32_t)speed, 4);
            delay_ms(5);
        }
        motion_pp_move_abs(node, (int32_t)pos);
    } else if (strncmp(cmd, "pr ", 3) == 0) {
        uint8_t node;
        long delta;
        long speed = 0;
        int n = sscanf(cmd, "pr %hhu %ld %ld", &node, &delta, &speed);

        if (n == 3) {
            canopen_send_sdo(node, 0x6081, 0x00, ODT_U32, (uint32_t)speed, 4);
            delay_ms(5);
        }

        sendNMT(node, 0x01);
        motion_pp_init_enable(node);
        motion_pp_move_rel(node, (int32_t)delta);
    } else if (strncmp(cmd, "cr ", 3) == 0) {
        uint8_t node;
        long delta;
        long speed = 0;
        int n = sscanf(cmd, "cr %hhu %ld %ld", &node, &delta, &speed);

        if (n == 3) {
            canopen_send_sdo(node, 0x6081, 0x00, ODT_U32, (uint32_t)speed, 4);
            delay_ms(5);
        }

        motion_pp_move_rel(node, (int32_t)delta);
    } else if (strncmp(cmd, "hm ", 3) == 0) {
        uint8_t node;
        int method;

        if (sscanf(cmd, "hm %hhu %d", &node, &method) == 2) {
            sendNMT(node, 0x01);
            motion_homing_run(node, (int8_t)method);
        } else {
            printf("用法: hm <node> <method>\r\n");
        }
        return;
    } else if (strncmp(cmd, "pt ", 3) == 0) {
        uint8_t node;
        long trq;

        if (sscanf(cmd, "pt %hhu %ld", &node, &trq) == 2) {
            motion_pt_run(node, (int16_t)trq);
        } else {
            printf("用法: pt <node> <torque (1000=100%%)>\r\n");
        }
        return;
    } else if (strncmp(cmd, "ct ", 3) == 0) {
        uint8_t node;
        long trq;

        if (sscanf(cmd, "ct %hhu %ld", &node, &trq) == 2) {
            motion_ct_set_torque(node, (int16_t)trq);
        } else {
            printf("用法: ct <node> <torque>\r\n");
        }
        return;
    } else if (strncmp(cmd, "status", 6) == 0) {
        printf("=== 从站反馈 ===\r\n");
        printf("状态字: 0x%04X\r\n", (unsigned)recv_statusword);
        printf("实际速度: %ld\r\n", (long)recv_actual_vel);
        printf("实际位置: %ld\r\n", (long)recv_actual_pos);
        printf("实际力矩: %d\r\n", (int)recv_actual_torque);
        return;
    } else if (strncmp(cmd, "halt", 4) == 0) {
        uint8_t node = 1;

        sscanf(cmd, "halt %hhu", &node);
        canopen_send_sdo(node, 0x6040, 0x00, ODT_U16, 0x010F, 2);
        return;
    } else if (strncmp(cmd, "qstop", 5) == 0) {
        uint8_t node = 1;

        sscanf(cmd, "qstop %hhu", &node);
        canopen_send_sdo(node, 0x6040, 0x00, ODT_U16, 0x0002, 2);
        return;
    } else if (strncmp(cmd, "log", 3) == 0) {
        char a[16] = {0};
        char b[16] = {0};
        unsigned id = 0;

        if (sscanf(cmd, "log %15s", a) == 1 && !strcmp(a, "status")) {
            canlog_status_print();
            return;
        }

        if (sscanf(cmd, "log %15s", a) == 1) {
            if (!strcmp(a, "on")) {
                canlog_enable(1);
                printf("log on\r\n");
                return;
            }
            if (!strcmp(a, "off")) {
                canlog_enable(0);
                printf("log off\r\n");
                return;
            }
        }

        if (sscanf(cmd, "log only %x", &id) == 1) {
            canlog_only_set((uint16_t)id);
            printf("log only = 0x%03X\r\n", (unsigned)((uint16_t)id));
            return;
        }

        if (sscanf(cmd, "log id %x %15s", &id, a) == 2) {
            uint16_t cob = (uint16_t)id;

            if (!strcmp(a, "off")) {
                canlog_blk_add(cob);
                printf("log id 0x%03X off\r\n", (unsigned)cob);
            } else if (!strcmp(a, "on")) {
                canlog_blk_del(cob);
                printf("log id 0x%03X on\r\n", (unsigned)cob);
            } else {
                printf("Usage: log id <cob_hex> <on|off>\r\n");
            }
            return;
        }

        if (sscanf(cmd, "log %15s %15s", a, b) == 2) {
            uint8_t en = (!strcmp(b, "on")) ? 1 : (!strcmp(b, "off")) ? 0 : 2;

            if (en == 2) {
                printf("Usage: log <hb|sdo|tpdo|rpdo|other> <on|off>\r\n");
                return;
            }
            if (!strcmp(a, "hb")) {
                canlog_class_enable(LOG_HB, en);
                printf("log hb %s\r\n", b);
                return;
            }
            if (!strcmp(a, "sdo")) {
                canlog_class_enable(LOG_SDO_RX, en);
                canlog_class_enable(LOG_SDO_TX, en);
                printf("log sdo %s\r\n", b);
                return;
            }
            if (!strcmp(a, "tpdo")) {
                canlog_class_enable(LOG_TPDO, en);
                printf("log tpdo %s\r\n", b);
                return;
            }
            if (!strcmp(a, "rpdo")) {
                canlog_class_enable(LOG_RPDO, en);
                printf("log rpdo %s\r\n", b);
                return;
            }
            if (!strcmp(a, "other")) {
                canlog_class_enable(LOG_OTHER, en);
                printf("log other %s\r\n", b);
                return;
            }

            printf("Unknown log class\r\n");
            return;
        }

        return;
    }

    printf("未知命令\r\n");
}
