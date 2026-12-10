/**
 * @file    drv_io_template.h
 * @brief   同步寄存器型驱动的固定函数移植契约模板
 * @details 复制为 drv_xxx_io.h 后，统一替换文件名、配置头、头保护符以及
 *          drv_xxx_ 和 DRV_XXX_ 前缀。核心和 port 实现均包含此契约。
 * @note    按器件取舍钩子并补全时限和恢复要求。普通任务或主循环调用。
 *          缓冲区只在同步调用期间借用，返回时 port 和硬件不再访问该缓冲区。
 * @author  （填写作者）
 * @version 1.0
 * @date    2026-08-21
 */
#ifndef DRV_XXX_IO_H
#define DRV_XXX_IO_H

#include <stdint.h>

#include "drv_xxx_conf.h"

#ifdef __cplusplus
extern "C"
{
#endif

/* ══════════════════════════ 移植层返回码 ══════════════════════════ */

#define DRV_XXX_IO_OK           0       /**< 操作按契约完成 */
#define DRV_XXX_IO_ERROR        (-1)    /**< 通用失败，调用方采用通用恢复路径 */
#define DRV_XXX_IO_TIMEOUT      (-2)    /**< 时间或等待预算耗尽 */
#define DRV_XXX_IO_NO_RESPONSE  (-3)    /**< 器件未应答 */
#define DRV_XXX_IO_BUSY         (-4)    /**< 资源忙，本次操作未开始 */
#define DRV_XXX_IO_PARAM        (-5)    /**< 参数无效，本次操作未开始 */

/* 默认在普通上下文调用。io_ctx 由 BSP 或调用方提供，须在绑定期间有效。
 * 只有实现明确不需要上下文时才允许空指针。dev_addr 的编码由契约定义，
 * 例如未经左移的 I2C 7 位地址或 SPI 片选号。
 * 平台错误按以上语义映射。IO_ERROR 用于通用失败，不透传 SDK 结果码。 */

/* ══════════════════════════ 同步寄存器接口 ══════════════════════════ */

/**
 * @brief   准备移植层资源
 * @details 调用方串行化初始化和其他访问。借用已就绪的总线时可直接返回成功。
 *          获取资源失败时，移植实现按逆序回滚本次取得的资源。保留共享资源的
 *          既有持有者。若成功后有自有资源需释放，配对定义反初始化及重试行为。
 * @param   io_ctx 移植上下文
 * @retval  DRV_XXX_IO_OK 就绪
 * @retval  其它 见移植层返回码，返回后应可按契约重试
 */
int drv_xxx_io_init(void *io_ctx);

/**
 * @brief   按器件定义的一次事务读寄存器
 * @details 仲裁覆盖配置至事务收尾，含所需的 repeated START 或连续 CS。
 *          等待必须有界。失败后停止或隔离操作，满足交接条件后才释放总线。
 * @param   io_ctx 移植上下文
 * @param   dev_addr 器件地址或片选号
 * @param   reg 目标寄存器地址
 * @param   val 输出地址，仅成功时可使用结果
 * @retval  DRV_XXX_IO_OK 读取成功
 * @retval  其它 见移植层返回码
 */
int drv_xxx_io_read_reg(void *io_ctx, uint8_t dev_addr, uint8_t reg, uint8_t *val);

/**
 * @brief   按器件定义的一次事务写寄存器
 * @details 使用与读事务相同的总线仲裁和失败收尾规则。超时或通用失败
 *          可能已经产生器件副作用，调用方按器件契约决定能否重试。
 * @param   io_ctx 移植上下文
 * @param   dev_addr 器件地址或片选号
 * @param   reg 目标寄存器地址
 * @param   val 待写入值
 * @retval  DRV_XXX_IO_OK 写入成功
 * @retval  其它 见移植层返回码
 */
int drv_xxx_io_write_reg(void *io_ctx, uint8_t dev_addr, uint8_t reg, uint8_t val);

/**
 * @brief   器件需要的毫秒等待。无此需求时可从契约中移除。
 * @details 成功时实际延时不小于请求值，并满足已声明的上界。计时源无法推进
 *          时，有界退出并返回错误。不得在 ISR 或屏蔽必要中断的状态调用。
 * @param   io_ctx 移植上下文
 * @param   ms 延时毫秒数，0 表示无等待
 * @retval  DRV_XXX_IO_OK 等待已完成
 * @retval  其它 见移植层返回码
 */
int drv_xxx_io_delay_ms(void *io_ctx, uint32_t ms);

/* ══════════════════════════ 可选函数（按 conf 裁剪） ══════════════════════════ */

#if DRV_XXX_USE_BURST

/**
 * @brief   在约定事务内连续读取寄存器
 * @details 仅在 DRV_XXX_USE_BURST=1 时实现。保持器件要求的事务范围、
 *          数据一致性和副作用。只有上述语义等价时才可拆为单字节事务。
 * @param   io_ctx 移植上下文
 * @param   dev_addr 器件地址或片选号
 * @param   reg 起始寄存器地址
 * @param   buf 读出缓冲区，仅成功时可使用结果
 * @param   len 读取字节数，须大于 0
 * @retval  DRV_XXX_IO_OK 读取成功
 * @retval  其它 见移植层返回码
 */
int drv_xxx_io_read_burst(void *io_ctx, uint8_t dev_addr, uint8_t reg,
                          uint8_t *buf, uint16_t len);

/**
 * @brief   在约定事务内连续写入寄存器
 * @details 器件禁止突发访问的寄存器由核心排除。失败可能已部分写入，按器件
 *          契约记录可知的完成量或恢复方式。
 * @param   io_ctx 移植上下文
 * @param   dev_addr 器件地址或片选号
 * @param   reg 起始寄存器地址
 * @param   buf 待写缓冲区
 * @param   len 写入字节数，须大于 0
 * @retval  DRV_XXX_IO_OK 写入成功
 * @retval  其它 见移植层返回码
 */
int drv_xxx_io_write_burst(void *io_ctx, uint8_t dev_addr, uint8_t reg,
                           const uint8_t *buf, uint16_t len);

#endif /* DRV_XXX_USE_BURST */

#if DRV_XXX_THREAD_SAFE

/**
 * @brief   获取已约定的状态锁或事务锁
 * @details 说明锁的归属、范围、顺序和嵌套规则。void 形态要求返回时已取得锁。
 *          若获取可失败或超时，改用能报告结果的契约。ISR 不等待任务级锁。
 *          短临界区按目标恢复原中断状态，并避免跨需要中断推进的操作。
 * @param   io_ctx 移植上下文
 */
void drv_xxx_io_lock(void *io_ctx);

/**
 * @brief   释放当前调用方已持有的锁
 * @param   io_ctx 与获取时相同的上下文
 */
void drv_xxx_io_unlock(void *io_ctx);

#endif /* DRV_XXX_THREAD_SAFE */

#ifdef __cplusplus
}
#endif

#endif /* DRV_XXX_IO_H */
