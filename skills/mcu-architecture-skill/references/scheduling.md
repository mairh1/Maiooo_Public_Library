# 时间片轮询 + 事件队列 + 状态机实现指南

## 1. 裸机运行模型演进

对于没有使用 RTOS 的单片机系统，程序运行模型通常经历以下演进：

1. **超级循环（Super Loop）**：`while(1)` 内部满屏 `delay_ms()`，CPU 在死等延时中空转，无法对外界输入做及时响应。
2. **时间片轮询（Time-Slice Polling）**：利用定时器中断（如 1ms SysTick）提供系统心跳，将各个任务按预定周期分频执行。
3. **时间片 + 事件驱动（Event-Driven）**：常规周期事务靠时间片轮询，突发动作（按键触发、串口收包）由事件队列解耦，随到随处理。

---

## 2. 混合调度架构设计

### 2.1 任务时间片调度表
调度器用静态任务表管理周期任务。模板在每趟主循环读取一次当前时间，迟到任务每趟至多运行一次，并从本趟时间重新计时。需要保持相位或补跑时应另外定义策略。

```c
static Sched_Task_t s_task_table[] =
{
    { Task_KeyScan,       10,  0 },
    { Task_SensorRead,   200,  0 },
    { Task_DisplayFlush,  50,  0 },
    { Task_EventDispatch,  0,  0 },  /* 每趟检查事件 */
};

#define TASK_COUNT (sizeof(s_task_table) / sizeof(s_task_table[0]))
```

### 2.2 事件队列（Event Queue）

[调度器模板](../templates/scheduler.h)默认有 16 个槽、15 个可用。事件按值复制，`param` 是 16 位。调用前应初始化，重置前停止 tick 与生产和消费。事件若引用另外的缓冲区，其寿命须单独约定。

模板要求一个不可重入的生产者和一个消费者。验证索引原子性、写入与发布 `head` 的顺序及读完与发布 `tail` 的顺序。多个或可嵌套 ISR 可在短临界区串行化完整投递，覆盖所有投递者并恢复原中断状态，或将各 ISR 分到独立队列并明确消费顺序。多核或存在无法屏蔽的投递者时，单个核屏蔽普通 IRQ 无法提供互斥。

以下板级与任务示意使用模板 API。溢出处理须适合 ISR，上报关键完成事件时应有可恢复的状态或计数。

```c
enum
{
    EVENT_KEY_CLICK = 1,
    EVENT_UART_PACKET_READY,
    APP_EVENT_BUDGET = 4, /* 项目按实测耗时选择 */
};

void EXTI0_IRQHandler(void)
{
    const Sched_Event_t event = { EVENT_KEY_CLICK, KEY_USER };

    EXTI_ClearFlag();
    if (!Scheduler_PostEvent(event))
    {
        Bsp_RecordEventOverflowFromIsr(event.id);
    }
}

void Task_EventDispatch(void)
{
    Sched_Event_t event;

    for (uint8_t handled = 0; handled < APP_EVENT_BUDGET; ++handled)
    {
        if (!Scheduler_GetEvent(&event))
        {
            break;
        }
        switch (event.id)
        {
            case EVENT_KEY_CLICK:
                App_OnKeyClick(event.param);
                break;
            case EVENT_UART_PACKET_READY:
                App_OnUartPacket(event.param);
                break;
            default:
                break;
        }
    }
}
```

---

### 2.3 主循环最小接线

把任务表、事件分发和下列入口放在同一示例文件中。任务数须在 `uint8_t` 范围内。BSP 先配置板级时钟和引脚，在调度器和事件上下文就绪后启用 tick 和投递中断。已有启动文件提供 IRQ 入口时，把调用接入项目拥有的处理函数。

```c
#include "scheduler.h"

extern void Bsp_Init(void);
extern void Bsp_StartSchedulerInterrupts(void);

int main(void)
{
    Bsp_Init();
    Scheduler_Init(s_task_table, (uint8_t)TASK_COUNT);
    Bsp_StartSchedulerInterrupts();

    for (;;)
    {
        Scheduler_Run();
    }
}

void SysTick_Handler(void)
{
    Scheduler_TickInc();
}
```

---

## 3. 分步处理有等待的任务

转换等待可拆为下面的两步。同步子操作须有界且满足单趟任务预算。例子要求 32 位毫秒 tick 在等待期间推进，超时优先于同时观察到的就绪。存在停钟路径时，BSP 须提供能继续计时的来源，或由其他独立机制终止等待。

```c
typedef enum
{
    SENSOR_STATE_IDLE,
    SENSOR_STATE_WAITING_DATA,
} SensorState_t;

void Task_SensorRead(void)
{
    static SensorState_t s_state = SENSOR_STATE_IDLE;
    static uint32_t s_start_tick;

    switch (s_state)
    {
        case SENSOR_STATE_IDLE:
            if (Sensor_SendStartCommand())
            {
                s_start_tick = Scheduler_GetTick();
                s_state = SENSOR_STATE_WAITING_DATA;
            }
            else
            {
                Sensor_HandleIoError();
            }
            break;

        case SENSOR_STATE_WAITING_DATA:
            if ((uint32_t)(Scheduler_GetTick() - s_start_tick) >= 500)
            {
                Sensor_HandleTimeout();
                s_state = SENSOR_STATE_IDLE;
            }
            else if (Sensor_IsDataReady())
            {
                if (!Sensor_ReadValue())
                {
                    Sensor_HandleIoError();
                }
                s_state = SENSOR_STATE_IDLE;
            }
            break;
    }
}
```

启动失败、读取失败或超时时，处理函数须依器件契约决定如何停止或隔离操作。进入空闲后再次启动的前提是上次操作已可安全交接。
