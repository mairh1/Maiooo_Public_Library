/**
 * @file    scheduler.h
 * @brief   轻量级时间片调度器与事件队列组件（通用裸机调度核心）
 * @note    事件队列只支持一个不可重入的生产者和一个消费者。ISR 与主循环之间
 *          的索引原子性及两向发布顺序须按目标验证。多个或可嵌套生产者须串行化
 *          投递或使用独立队列。tick 须有唯一写者和一致的读取方式。
 */

#ifndef SCHEDULER_H
#define SCHEDULER_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C"
{
#endif

/* 槽位数量。留一个空槽区分满与空，可存 SCHED_EVENT_QUEUE_SIZE - 1 个事件。 */
#define SCHED_EVENT_QUEUE_SIZE   16

/**
 * @brief 事件对象定义
 */
typedef struct
{
    uint16_t id;      /**< 事件类型 ID */
    uint16_t param;   /**< 事件携带的 16 位简短参数 */
} Sched_Event_t;

/**
 * @brief 时间片任务项定义
 */
typedef struct
{
    void (*task_func)(void);  /**< 任务执行函数（必须非阻塞） */
    uint32_t interval_ms;     /**< 执行周期 (ms), 设为 0 表示每次主循环均检查 */
    uint32_t last_run_tick;   /**< 上次运行的时间戳 (内部管理) */
} Sched_Task_t;

/**
 * @brief 初始化调度器，并重置 tick 和事件队列
 * @param tasks       可写任务表，须在调度期间保持有效。空指针表示无任务。
 * @param task_count  任务数量
 * @note  初始化或重置前停止 tick、投递、消费和任务轮询。
 */
void Scheduler_Init(Sched_Task_t *tasks, uint8_t task_count);

/**
 * @brief 由唯一写者每毫秒调用一次，例如已配置好的 SysTick ISR
 */
void Scheduler_TickInc(void);

/**
 * @brief 获取从初始化开始的毫秒计数，按 uint32_t 回绕
 * @note  须保证整值读取。依赖其计时的场景还须保证 tick 推进和及时采样。
 */
uint32_t Scheduler_GetTick(void);

/**
 * @brief 向事件队列投递事件（仅限已验证的单生产者上下文）
 * @param event 待投递事件
 * @return true 投递成功。队列满时返回 false，拒绝新事件并保留已入队事件。
 */
bool Scheduler_PostEvent(Sched_Event_t event);

/**
 * @brief 从事件队列拉取一个事件进行消费
 * @param out_event 接收事件指针
 * @return true 成功获取，false 表示队列为空或输出指针为空
 */
bool Scheduler_GetEvent(Sched_Event_t *out_event);

/**
 * @brief 调度器主轮询函数，放置在 main() 的 while(1) 大循环中
 */
void Scheduler_Run(void);

#ifdef __cplusplus
}
#endif

#endif /* SCHEDULER_H */
