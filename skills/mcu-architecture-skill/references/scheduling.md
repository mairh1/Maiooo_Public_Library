# 时间片轮询 + 事件队列 + 状态机实现指南

## 1. 裸机运行模型演进

对于没有使用 RTOS 的单片机系统，程序运行模型通常经历以下演进：

1. **超级循环（Super Loop）**：`while(1)` 内部满屏 `delay_ms()`，CPU 在死等延时中空转，无法对外界输入做及时响应。
2. **时间片轮询（Time-Slice Polling）**：利用定时器中断（如 1ms SysTick）提供系统心跳，将各个任务按预定周期分频执行。
3. **时间片 + 事件驱动（Event-Driven）**：常规周期事务靠时间片轮询，突发动作（按键触发、串口收包）由事件队列解耦，随到随处理。

---

## 2. 混合调度架构设计

### 2.1 任务时间片调度表
时间片调度器通过静态任务数组管理周期任务，任务项直接复用 `templates/scheduler.h` 中的 `Sched_Task_t`（每个任务约 8~12 字节）：

```c
static Sched_Task_t s_task_table[] = {
    { Task_KeyScan,        10,  0 },  /* 10ms 扫描一次按键 */
    { Task_SensorRead,    200,  0 },  /* 200ms 采集一次传感器数据 */
    { Task_DisplayFlush,   50,  0 },  /* 50ms 刷新一次显示界面 */
    { Task_EventDispatch,  0,  0 },  /* 0ms 表示每次主循环都执行（事件队列处理） */
};

#define TASK_COUNT    (sizeof(s_task_table) / sizeof(s_task_table[0]))
```

### 2.2 事件队列（Event Queue）
事件驱动负责在前台中断与后台任务之间搭起桥梁。事件对象直接复用 `Scheduler_PostEvent` / `Scheduler_GetEvent` 的 `Sched_Event_t`，`id` 字段承载事件类型：

```c
typedef enum
{
    EVENT_NONE = 0,
    EVENT_KEY_CLICK,
    EVENT_UART_PACKET_READY,
    EVENT_BATTERY_LOW,
} Event_Id_t;
```

#### 中断中投递：
```c
void EXTI0_IRQHandler(void)
{
    EXTI_ClearFlag();
    Sched_Event_t evt = { .id = EVENT_KEY_CLICK, .param = KEY_USER };
    (void)Scheduler_PostEvent(evt); /* 队列满返回 false：事件被丢弃，调用方可统计/上报 */
}
```

#### 主循环中消费：
```c
void Task_EventDispatch(void)
{
    Sched_Event_t evt;
    while (Scheduler_GetEvent(&evt))
    {
        switch (evt.id)
        {
            case EVENT_KEY_CLICK:
                App_OnKeyClick(evt.param);
                break;
            case EVENT_UART_PACKET_READY:
                App_OnUartPacket(evt.param);
                break;
            default:
                break;
        }
    }
}
```

### 2.3 主循环最小接线

```c
#include "scheduler.h"

extern void Bsp_Init(void); /* 时钟、引脚、1ms SysTick 初始化 */

int main(void)
{
    Bsp_Init();
    Scheduler_Init(s_task_table, (uint8_t)TASK_COUNT);

    for (;;)
    {
        Scheduler_Run();
    }
}

/* 1ms SysTick 中断服务函数 */
void SysTick_Handler(void)
{
    Scheduler_TickInc();
}
```

ISR 与主循环之间只通过 `Scheduler_PostEvent` / `Scheduler_GetEvent` 交换事件，ISR 内不得直接执行业务逻辑。

---

## 3. 有限状态机（FSM）消灭长耗时

对于必须分步完成、且步骤间存在耗时的业务（如发 AT 指令等待回应、传感器上电等待稳定），**严禁在任务内使用 `delay`**，必须使用非阻塞状态机：

```c
typedef enum
{
    SENSOR_STATE_IDLE,
    SENSOR_STATE_TRIGGER,
    SENSOR_STATE_WAITING_DATA,
} SensorState_t;

void Task_SensorRead(void)
{
    static SensorState_t s_state = SENSOR_STATE_IDLE;
    static uint32_t s_start_tick = 0;

    switch (s_state)
    {
        case SENSOR_STATE_IDLE:
            Sensor_SendStartCommand();
            s_start_tick = Scheduler_GetTick();
            s_state = SENSOR_STATE_WAITING_DATA;
            break;

        case SENSOR_STATE_WAITING_DATA:
            if (Sensor_IsDataReady())
            {
                Sensor_ReadValue();
                s_state = SENSOR_STATE_IDLE;
            }
            else if ((Scheduler_GetTick() - s_start_tick) > 500U) /* 500ms 超时 */
            {
                Sensor_HandleTimeout();
                s_state = SENSOR_STATE_IDLE;
            }
            break;
    }
}
```
通过状态机，当前任务每次检查仅需几十纳秒，未完成则直接让出 CPU，绝不拖累其他任务的执行。
