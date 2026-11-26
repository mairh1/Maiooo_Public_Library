/**
 * @file    button_conf.h
 * @brief   单按键事件库模块配置
 * @author  Maiooo
 * @version 1.0.0
 * @date    2026-11-13
 *
 * @details
 * 全部配置宏集中在本文件，均带 #ifndef 默认值，可通过编译器命令行
 * -D 覆盖，禁止修改模块源码来配置。
 *
 * 功能开关置 0 后，对应的事件枚举值、配置结构体字段与核心状态机
 * 代码一起被 #if 裁剪，被裁剪的符号不再存在（误用时编译期报错），
 * 不占用任何 Flash / RAM 空间。
 *
 * 时间参数宏仅作为 BUTTON_CONFIG_DEFAULT 便利宏的默认值来源，
 * 实际生效值以用户填入 button_config_t 的字段为准。
 *
 * @attention 所有开关只接受数值 0 或 1；不要写成 true / false 等
 *            其它形式（在严格 -std=c99 下 true 会被预处理为 0，
 *            导致功能被静默关闭）。
 */

#ifndef BUTTON_CONF_H
#define BUTTON_CONF_H

/* ══════════════════════════════════════════════════════════════════════════
 *  功能开关（1 = 启用，0 = 编译期裁剪）
 * ══════════════════════════════════════════════════════════════════════════ */

/**
 * @brief 双击识别开关
 *
 * 置 1：提供 BUTTON_EVT_DOUBLE_CLICK 事件与 double_gap_ms 配置字段，
 *       有效点击释放后等待双击窗口，窗口内第二次有效点击释放时
 *       立即上报双击，窗口超时才上报单击。
 * 置 0：剔除双击事件、字段与等待状态，有效点击释放立即上报单击。
 */
#ifndef BUTTON_CFG_USE_DOUBLE_CLICK
#define BUTTON_CFG_USE_DOUBLE_CLICK     1
#endif

#if (BUTTON_CFG_USE_DOUBLE_CLICK != 0) && (BUTTON_CFG_USE_DOUBLE_CLICK != 1)
#error "BUTTON_CFG_USE_DOUBLE_CLICK 必须为 0 或 1"
#endif

/**
 * @brief 长按识别开关
 *
 * 置 1：提供 BUTTON_EVT_LONG_PRESS 事件与 long_press_ms 配置字段，
 *       按住达到阈值立即上报一次长按，本次按住不再产生点击事件。
 * 置 0：剔除长按事件、字段与判定代码，超过点击时长上限的按住
 *       在释放时仅判为无效点击，无任何事件。
 */
#ifndef BUTTON_CFG_USE_LONG_PRESS
#define BUTTON_CFG_USE_LONG_PRESS       1
#endif

#if (BUTTON_CFG_USE_LONG_PRESS != 0) && (BUTTON_CFG_USE_LONG_PRESS != 1)
#error "BUTTON_CFG_USE_LONG_PRESS 必须为 0 或 1"
#endif

/* ══════════════════════════════════════════════════════════════════════════
 *  默认时间参数（毫秒，仅供 BUTTON_CONFIG_DEFAULT 宏使用）
 * ══════════════════════════════════════════════════════════════════════════ */

/** @brief 按下消抖判定时间默认值（毫秒），0 表示不消抖 */
#ifndef BUTTON_CFG_DEBOUNCE_PRESS_MS
#define BUTTON_CFG_DEBOUNCE_PRESS_MS    20u
#endif

/** @brief 释放消抖判定时间默认值（毫秒），0 表示不消抖 */
#ifndef BUTTON_CFG_DEBOUNCE_RELEASE_MS
#define BUTTON_CFG_DEBOUNCE_RELEASE_MS  20u
#endif

/** @brief 有效点击最短持续时间默认值（毫秒） */
#ifndef BUTTON_CFG_CLICK_MIN_MS
#define BUTTON_CFG_CLICK_MIN_MS         20u
#endif

/** @brief 有效点击最长持续时间默认值（毫秒） */
#ifndef BUTTON_CFG_CLICK_MAX_MS
#define BUTTON_CFG_CLICK_MAX_MS         300u
#endif

#if BUTTON_CFG_USE_DOUBLE_CLICK
/** @brief 双击判定窗口默认值（毫秒），自第一次有效点击释放起算 */
#ifndef BUTTON_CFG_DOUBLE_GAP_MS
#define BUTTON_CFG_DOUBLE_GAP_MS        400u
#endif
#endif

#if BUTTON_CFG_USE_LONG_PRESS
/** @brief 长按触发阈值默认值（毫秒），须大于点击时长上限 */
#ifndef BUTTON_CFG_LONG_PRESS_MS
#define BUTTON_CFG_LONG_PRESS_MS        1000u
#endif
#endif

/* 注：空指针与配置有效性检查始终保留，不受编译期配置影响，
 *     避免"置 0 也省不到代码"的死开关。 */

#endif /* BUTTON_CONF_H */