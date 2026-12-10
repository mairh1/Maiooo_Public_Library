/**
 * @file    drv_conf_template.h
 * @brief   同步寄存器型驱动配置模板
 * @details 复制为 drv_xxx_conf.h 后，把文件名、include、头保护符和 DRV_XXX_
 *          前缀统一替换为实际模块名。所有配置宏使用 #ifndef 提供默认值。
 * @note    关闭功能时同步裁剪实现及不再使用的 IO 钩子。公共 API 是否保留
 *          并返回 ERR_NOT_SUPPORTED 由驱动文档约定。
 * @author  （填写作者）
 * @version 1.0
 * @date    2026-08-21
 */
#ifndef DRV_XXX_CONF_H
#define DRV_XXX_CONF_H

/* 构建目标可定义 DRV_XXX_CONFIG_HEADER 为项目头的带引号名称。
 * 项目头的宏也使用 #ifndef，优先级为 -D、项目头、默认值。
 * 核心、port 与消费公共头的编译单元须使用同一有效配置。 */
#ifdef DRV_XXX_CONFIG_HEADER
#include DRV_XXX_CONFIG_HEADER
#endif

/* ══════════════════════ 功能裁剪开关（1=启用，0=裁剪） ══════════════════════ */

#ifndef DRV_XXX_USE_BURST
#define DRV_XXX_USE_BURST        1   /**< 块传输功能要求 port 兑现连续事务契约 */
#endif

/* ══════════════════════ 器件变体选择 ══════════════════════ */

#ifndef DRV_XXX_VARIANT
#define DRV_XXX_VARIANT          0   /**< 用于硬件无法识别的子型号 */
#endif

/* ══════════════════════ 调试 / 校验选项 ══════════════════════ */

#ifndef DRV_XXX_VERIFY_WRITES
#define DRV_XXX_VERIFY_WRITES    0   /**< 1=写后读回，仅用于支持且无不良副作用的寄存器 */
#endif

/* ══════════════════════ 任务上下文的互斥钩子 ══════════════════════ */

#ifndef DRV_XXX_THREAD_SAFE
#define DRV_XXX_THREAD_SAFE      0   /**< 1=提供约定的 io_lock/io_unlock 钩子 */
#endif

#endif /* DRV_XXX_CONF_H */
