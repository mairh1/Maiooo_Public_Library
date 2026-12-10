/**
 * @file    ringbuffer.h
 * @brief   单生产者单消费者（SPSC）环形缓冲区示意
 * @note    并发使用仅限一个不可重入的生产者和一个消费者。须验证索引原子性、
 *          写入后发布 head 以及读完后发布 tail 的顺序。需要时使用目标支持的原子
 *          操作或短临界区。volatile 本身不提供这些保证。
 */

#ifndef RINGBUFFER_H
#define RINGBUFFER_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C"
{
#endif

typedef struct
{
    uint8_t *buffer;            /**< 缓冲区内存指针 */
    uint32_t capacity;          /**< 缓冲区总容量 */
    volatile uint32_t head;     /**< 写入游标 (由生产者更新) */
    volatile uint32_t tail;     /**< 读取游标 (由消费者更新) */
} RingBuffer_t;

/**
 * @brief 初始化环形缓冲区，调用方须先停止生产和消费
 * @note  storage 至少有 capacity 字节，在使用期间保持有效。
 *        有效容量为 capacity - 1。空 rb 不执行操作，空 storage 或 capacity
 *        小于 2 时禁用队列。有效实例须先初始化。
 */
static inline void RingBuffer_Init(RingBuffer_t *rb, uint8_t *storage, uint32_t capacity)
{
    if (rb == NULL)
    {
        return;
    }
    rb->capacity = storage != NULL && capacity >= 2 ? capacity : 0;
    rb->buffer = rb->capacity != 0 ? storage : NULL;
    rb->head = 0;
    rb->tail = 0;
}

/**
 * @brief 获取已存储的字节数
 * @note  并发时为游标快照。需要精确统计须按目标同步，出入队结果以返回值为准。
 */
static inline uint32_t RingBuffer_GetUsed(const RingBuffer_t *rb)
{
    if (rb == NULL || rb->capacity < 2)
    {
        return 0;
    }
    uint32_t head = rb->head;
    uint32_t tail = rb->tail;
    if (head >= tail)
    {
        return head - tail;
    }
    return rb->capacity - (tail - head);
}

/**
 * @brief 获取剩余可用空间
 */
static inline uint32_t RingBuffer_GetFree(const RingBuffer_t *rb)
{
    if (rb == NULL || rb->capacity < 2)
    {
        return 0;
    }
    return rb->capacity - 1 - RingBuffer_GetUsed(rb);
}

/**
 * @brief 压入单个字节
 */
static inline bool RingBuffer_Put(RingBuffer_t *rb, uint8_t byte)
{
    if (rb == NULL || rb->buffer == NULL || rb->capacity < 2)
    {
        return false;
    }
    uint32_t next_head = (rb->head + 1) % rb->capacity;
    if (next_head == rb->tail)
    {
        return false; /* 满 */
    }
    rb->buffer[rb->head] = byte;
    rb->head = next_head;
    return true;
}

/**
 * @brief 弹出单个字节，空输出指针返回 false 并保留队头
 */
static inline bool RingBuffer_Get(RingBuffer_t *rb, uint8_t *byte)
{
    if (rb == NULL || byte == NULL || rb->buffer == NULL || rb->capacity < 2)
    {
        return false;
    }
    if (rb->head == rb->tail)
    {
        return false; /* 空 */
    }
    *byte = rb->buffer[rb->tail];
    rb->tail = (rb->tail + 1) % rb->capacity;
    return true;
}

#ifdef __cplusplus
}
#endif

#endif /* RINGBUFFER_H */
