#include "delay.h"
#include "sys.h"
#include "usart.h"
#include "can.h"
#include "canfestival.h"
#include "canfestival_can.h"
#include "canfestival_timer.h"
#include "canfestival_master.h"
#include "can_rxlog.h"
#include "cmd_usart.h"
#include <stdio.h>

void usart_Init(u32 baudrate);
void markStartupDone(void);

int main(void)
{
    char uart_buf[128];

    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);

    SystemInit();
    SysTick_Config(SystemCoreClock / 1000);

    delay_init();

    TIM3_Int_Init(4999, 71);

    usart_Init(115200);

    canfestival_can_init(CAN_SJW_1tq, CAN_BS2_5tq, CAN_BS1_6tq, 3, CAN_Mode_Normal);

    setNodeId(&Master_Data, 0x7F);
    setState(&Master_Data, Initialisation);
    setState(&Master_Data, Pre_operational);
    setState(&Master_Data, Operational);

    markStartupDone();

    delay_ms(50);

    printf("主站启动完成\r\n");

    while (1) {
        if (USART_Gets(uart_buf, sizeof(uart_buf))) {
            parse_uart_cmd(uart_buf);
        }

        can_rxlog_poll_print();
    }
}
