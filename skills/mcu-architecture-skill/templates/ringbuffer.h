/**
 * @file    ringbuffer.h
 * @brief   单生产者单消费者（SPSC）环形缓冲区
 * @note    适用于中断（生产者）与主循环（消费者）之间的安全数据交换。
 *          32 位 MCU 上 head/tail 读写为原子操作，无需关中断；
 *          8 位 MCU 需改用 8 位索引，或在读写处加临界区。
 * @pre     capacity >= 2，且建议取 2 的幂以将取模优化为位与。
 */

#ifndef RINGBUFFER_H
#define RINGBUFFER_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    uint8_t *buffer;            /**< 缓冲区内存指针 */
    uint32_t capacity;          /**< 缓冲区总容量 */
    volatile uint32_t head;     /**< 写入游标 (由生产者更新) */
    volatile uint32_t tail;     /**< 读取游标 (由消费者更新) */
} RingBuffer_t;

/**
 * @brief 初始化环形缓冲区
 * @param capacity 容量，必须 >= 2；非法参数将置为空缓冲区
 */
static inline void RingBuffer_Init(RingBuffer_t *rb, uint8_t *storage, uint32_t capacity)
{
    if ((rb == (void *)0) || (storage == (void *)0) || (capacity < 2U))
    {
        if (rb != (void *)0)
        {
            rb->buffer = (void *)0;
            rb->capacity = 0;
            rb->head = 0;
            rb->tail = 0;
        }
        return;
    }

    rb->buffer = storage;
    rb->capacity = capacity;
    rb->head = 0;
    rb->tail = 0;
}

/**
 * @brief 获取已存储的字节数
 */
static inline uint32_t RingBuffer_GetUsed(const RingBuffer_t *rb)
{
    uint32_t head;
    uint32_t tail;

    if ((rb == (void *)0) || (rb->capacity < 2U))
    {
        return 0;
    }

    head = rb->head;
    tail = rb->tail;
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
    if ((rb == (void *)0) || (rb->capacity < 2U))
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
    uint32_t next_head;

    if ((rb == (void *)0) || (rb->buffer == (void *)0) || (rb->capacity < 2U))
    {
        return false;
    }

    next_head = (rb->head + 1) % rb->capacity;
    if (next_head == rb->tail)
    {
        return false; /* 满 */
    }

    rb->buffer[rb->head] = byte;
    rb->head = next_head;
    return true;
}

/**
 * @brief 弹出单个字节
 */
static inline bool RingBuffer_Get(RingBuffer_t *rb, uint8_t *byte)
{
    uint32_t next_tail;

    if ((rb == (void *)0) || (byte == (void *)0) || (rb->buffer == (void *)0) || (rb->capacity < 2U))
    {
        return false;
    }
    if (rb->head == rb->tail)
    {
        return false; /* 空 */
    }

    *byte = rb->buffer[rb->tail];
    next_tail = (rb->tail + 1) % rb->capacity;
    rb->tail = next_tail;
    return true;
}

#ifdef __cplusplus
}
#endif

#endif /* RINGBUFFER_H */
