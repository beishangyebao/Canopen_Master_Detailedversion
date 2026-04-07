#include "motion_ctrl.h"
#include "can_utils.h"
#include "delay.h"
#include <stdio.h>

#define RPDO1_COBID 0x201
#define RPDO2_COBID 0x301

static void rpdo1_send_pp(uint8_t node, uint16_t cw, int8_t mode, int32_t pos)
{
    uint8_t buf[7];

    (void)node;
    can_utils_put_u16_le(&buf[0], cw);
    buf[2] = (uint8_t)mode;
    can_utils_put_u32_le(&buf[3], (uint32_t)pos);

    can_utils_send_ext(RPDO1_COBID, buf, 7);

    printf("[RPDO1-PP] CW=0x%04X Mode=%d Pos=%ld -> COB-ID=0x%03X\r\n",
           cw, (int)mode, (long)pos, RPDO1_COBID);
}

static void rpdo2_send_pv(uint8_t node, int32_t vel)
{
    uint8_t buf[6];

    (void)node;
    can_utils_put_u32_le(&buf[0], (uint32_t)vel);
    can_utils_put_u16_le(&buf[4], 0);

    can_utils_send_ext(RPDO2_COBID, buf, 6);

    printf("[RPDO2-PV] Vel=%ld -> COB-ID=0x%03X\r\n",
           (long)vel, RPDO2_COBID);
}

static void rpdo2_send_pt(uint8_t node, int16_t torque)
{
    uint8_t buf[6];

    (void)node;
    can_utils_put_u32_le(&buf[0], 0);
    can_utils_put_u16_le(&buf[4], (uint16_t)torque);

    can_utils_send_ext(RPDO2_COBID, buf, 6);

    printf("[RPDO2-PT] Torque=%d -> COB-ID=0x%03X\r\n",
           (int)torque, RPDO2_COBID);
}

static void pv_set_speed_sdo(uint8_t node, int32_t speed)
{
    canopen_send_sdo(node, 0x60FF, 0x00, ODT_U32, (uint32_t)speed, 4);
    printf("[PV-SDO] node=%u speed=%ld\r\n", node, (long)speed);
}

void motion_pv_run(uint8_t node, int32_t speed)
{
    canopen_send_sdo(node, 0x6060, 0x00, ODT_I8, 0x03, 1);

    canopen_send_sdo(node, 0x6040, 0x00, ODT_U16, 0x0006, 2);
    canopen_send_sdo(node, 0x6040, 0x00, ODT_U16, 0x0007, 2);
    canopen_send_sdo(node, 0x6040, 0x00, ODT_U16, 0x000F, 2);

    delay_ms(10);

    rpdo2_send_pv(node, speed);

    printf("[PV] node=%u speed=%ld via RPDO2(0x%03X)\r\n",
           node, (long)speed, RPDO2_COBID);
}

void motion_cv_set_speed(uint8_t node, int32_t speed)
{
    rpdo2_send_pv(node, speed);
}

void motion_pp_init_enable(uint8_t node)
{
    canopen_send_sdo(node, 0x6060, 0x00, ODT_I8, 0x01, 1);

    canopen_send_sdo(node, 0x6040, 0x00, ODT_U16, 0x0006, 2);
    delay_ms(5);
    canopen_send_sdo(node, 0x6040, 0x00, ODT_U16, 0x0007, 2);
    delay_ms(5);
    canopen_send_sdo(node, 0x6040, 0x00, ODT_U16, 0x000F, 2);
    delay_ms(10);
}

static void pp_move_trigger(uint8_t node, int32_t target, uint8_t is_relative)
{
    uint16_t cw_base = 0x000F;
    uint16_t cw_clear;
    uint16_t cw_set;

    cw_base |= (1 << 5);
    if (is_relative) {
        cw_base |= (1 << 6);
    }

    cw_clear = cw_base & ~(1 << 4);
    cw_set = cw_base | (1 << 4);

    rpdo1_send_pp(node, cw_clear, 0x01, target);
    delay_ms(2);

    rpdo1_send_pp(node, cw_set, 0x01, target);
    delay_ms(2);

    rpdo1_send_pp(node, cw_clear, 0x01, target);

    printf("[PP] Node %u Move %s -> %ld (via RPDO1)\r\n",
           node, is_relative ? "REL" : "ABS", (long)target);
}

void motion_pp_move_abs(uint8_t node, int32_t target_abs)
{
    pp_move_trigger(node, target_abs, 0);
}

void motion_pp_move_rel(uint8_t node, int32_t distance)
{
    pp_move_trigger(node, distance, 1);
}

static void helper_set_profile_speed(uint8_t node, long speed)
{
    canopen_send_sdo(node, 0x6081, 0x00, ODT_U32, (uint32_t)speed, 4);
    delay_ms(5);

    printf("Set Profile Speed: %ld\r\n", speed);
}

void motion_homing_run(uint8_t node, int8_t method)
{
    if (canopen_send_sdo(node, 0x6060, 0x00, ODT_I8, 0x06, 1)) {
        return;
    }
    if (canopen_send_sdo(node, 0x6098, 0x00, ODT_I8, (uint32_t)(uint8_t)method, 1)) {
        return;
    }

    canopen_send_sdo(node, 0x6040, 0x00, ODT_U16, 0x0006, 2);
    delay_ms(5);
    canopen_send_sdo(node, 0x6040, 0x00, ODT_U16, 0x0007, 2);
    delay_ms(5);
    canopen_send_sdo(node, 0x6040, 0x00, ODT_U16, 0x000F, 2);
    delay_ms(10);

    canopen_send_sdo(node, 0x6040, 0x00, ODT_U16, 0x001F, 2);

    printf("[Homing] Node %u Method %d Started.\r\n", node, method);
}

static void pt_set_torque_sdo(uint8_t node, int16_t torque)
{
    canopen_send_sdo(node, 0x6071, 0x00, ODT_I16, (uint32_t)(uint16_t)torque, 2);
    printf("[PT-SDO] node=%u target_torque=%d\r\n", node, torque);
}

static void pt_init_enable(uint8_t node)
{
    if (canopen_send_sdo(node, 0x6060, 0x00, ODT_I8, 0x04, 1) != 0) {
        return;
    }

    canopen_send_sdo(node, 0x6040, 0x00, ODT_U16, 0x0006, 2);
    delay_ms(5);
    canopen_send_sdo(node, 0x6040, 0x00, ODT_U16, 0x0007, 2);
    delay_ms(5);
    canopen_send_sdo(node, 0x6040, 0x00, ODT_U16, 0x000F, 2);
    delay_ms(10);

    printf("[PT] Node %u Mode=4 (Torque) Enabled.\r\n", node);
}

void motion_pt_run(uint8_t node, int16_t torque)
{
    sendNMT(node, 0x01);
    delay_ms(5);

    pt_init_enable(node);
    rpdo2_send_pt(node, torque);
}

void motion_ct_set_torque(uint8_t node, int16_t torque)
{
    rpdo2_send_pt(node, torque);
}
