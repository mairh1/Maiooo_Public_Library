/**
 * @file    config_global.h
 * @brief   系统参数、全局宏定义与纯类型声明
 * @note    本文件必须平台无关：仅允许包含 C 标准库头，禁止包含 vendor/、
 *          芯片外设头或 bsp/；不得定义变量或函数。
 */

#ifndef CONFIG_GLOBAL_H
#define CONFIG_GLOBAL_H

#include <stdint.h>
#include <stdbool.h>

/* 系统节拍 */
#define CFG_SYSTICK_HZ                  (1000U)          /* SysTick 频率：1ms 心跳 */
#define CFG_TICK_MS                     (1000U / CFG_SYSTICK_HZ)

/* 通信超时预算（单位：ms） */
#define CFG_TIMEOUT_UART_MS             (100U)
#define CFG_TIMEOUT_I2C_MS              (50U)
#define CFG_TIMEOUT_SPI_MS              (50U)

/* 缓冲区尺寸（建议取 2 的幂，便于取模优化为位与） */
#define CFG_UART_RX_BUFFER_SIZE         (256U)
#define CFG_UART_TX_BUFFER_SIZE         (256U)
#define CFG_EVENT_QUEUE_SIZE            (16U)

/* 周期任务时间片（单位：ms） */
#define CFG_TASK_KEYSCAN_MS             (10U)
#define CFG_TASK_SENSOR_MS              (200U)
#define CFG_TASK_DISPLAY_MS             (50U)

/* 纯类型声明 */
typedef uint32_t Tick_t;        /**< 系统节拍计数值 */
typedef uint32_t Timeout_t;     /**< 超时预算（ms） */

#endif /* CONFIG_GLOBAL_H */
