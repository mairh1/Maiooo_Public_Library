/**
 * @file    button.h
 * @brief   单按键事件库模块头文件
 * @author  Maiooo
 * @version 1.0.0
 * @date    2026-11-13
 *
 * @details
 * 提供定时器驱动的单按键手势识别（单击 / 双击 / 长按），适用于
 * 嵌入式场景。
 *
 * 核心设计：
 * - 纯软件中间件：电平与毫秒时间戳由调用者周期性喂入
 *   @ref button_process，库内零硬件访问、零平台依赖
 * - 配置与实例分离：回调 / 上下文 / 时间参数集中到
 *   @ref button_config_t，由用户定义为 const 对象（编译进 ROM）；
 *   运行实例 @ref button_t 仅保存配置指针与状态，32 位平台占
 *   16 字节 RAM
 * - 时间戳消抖（非计数）：按下 / 释放分别消抖，原始电平跳变即
 *   重启消抖计时；消抖锚点与手势计时锚点分离，按住中的毛刺
 *   不会污染长按 / 点击计时
 * - 全部时间判定采用无符号差值比较，毫秒时基回绕安全；采样
 *   间隔变大（主循环卡顿 / 低功耗恢复）时按真实时间差推进
 * - 上电保护：初始化后若按键已按住，须先等到一次释放才开始识别
 * - 双击 / 长按两个可选特性均可通过 button_conf.h 编译期裁剪，
 *   不使用则零代码空间
 * - 纯 C99：无 OS API、无动态内存、无静态全局状态，天然多实例
 *
 * @ingroup middleware_button
 *
 * @par 使用示例
 * @code
 * // 1. 事件回调（在 button_process 调用者上下文同步执行）
 * static void on_button(button_t * btn, button_event_t event, void * user_data)
 * {
 *     (void)btn;
 *     (void)user_data;
 *     switch (event)
 *     {
 *         case BUTTON_EVT_SINGLE_CLICK:
 *             break;
 *         case BUTTON_EVT_DOUBLE_CLICK:
 *             break;
 *         case BUTTON_EVT_LONG_PRESS:
 *             break;
 *         default:
 *             break;
 *     }
 * }
 *
 * // 2. 静态配置（const，编译进 ROM；时间参数用默认值）
 * static const button_config_t s_cfg = BUTTON_CONFIG_DEFAULT(on_button, NULL);
 *
 * // 3. 定义实例并初始化（静态实例天然清零）
 * static button_t s_btn;
 * button_init(&s_btn, &s_cfg);
 *
 * // 4. 定时器钩子中周期喂入（如每 5ms 一次，active-low 按键）
 * button_process(&s_btn, (GPIO_ReadPin() == 0), now_ms);
 * @endcode
 *
 * @attention
 * - 回调在 @ref button_process 内同步执行，每次调用至多触发一次
 *   回调；回调必须短小（只置标志 / 写事件槽），不得阻塞，
 *   以便在 SysTick 等中断上下文直接调用。
 * - 回调内不得重新初始化同一实例；如需复位，请在回调返回后执行。
 * - 模块本身不关中断、不加锁：同一实例只允许在一个上下文喂入，
 *   并发互斥由调用方保证。
 * - 实例使用前必须清零（静态实例天然满足），且须先成功调用
 *   @ref button_init；未初始化时 @ref button_process 返回
 *   @ref BUTTON_ERR_NOT_INITIALIZED。
 * - 短于采样周期的电平毛刺无法被采到，属采样固有局限。
 */

#ifndef BUTTON_H
#define BUTTON_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#include "button_conf.h"

#ifdef __cplusplus
extern "C"
{
#endif

/* ══════════════════════════════════════════════════════════════════════════
 *  返回值定义
 * ══════════════════════════════════════════════════════════════════════════ */

/**
 * @brief 按键操作返回码
 */
typedef enum
{
    BUTTON_OK                  =  0,   /**< 操作成功 */
    BUTTON_ERR_NULL_PTR        = -1,   /**< 空指针错误（实例 / 配置 / 回调为 NULL） */
    BUTTON_ERR_INVALID_CONFIG  = -2,   /**< 时间参数非法（见 button_init 校验规则） */
    BUTTON_ERR_NOT_INITIALIZED = -3    /**< 实例未绑定有效配置 */
} button_status_t;

/* ══════════════════════════════════════════════════════════════════════════
 *  类型定义
 * ══════════════════════════════════════════════════════════════════════════ */

/** @brief 前向声明 */
typedef struct button_s button_t;

/**
 * @brief 按键手势事件
 */
typedef enum
{
    BUTTON_EVT_SINGLE_CLICK = 0,   /**< 单击：双击窗口超时后上报；关闭双击时有效点击释放即报 */
#if BUTTON_CFG_USE_DOUBLE_CLICK
    BUTTON_EVT_DOUBLE_CLICK,       /**< 双击：窗口内第二次有效点击释放时立即上报 */
#endif
#if BUTTON_CFG_USE_LONG_PRESS
    BUTTON_EVT_LONG_PRESS          /**< 长按：按住达到阈值立即上报一次，本次按住不再产生点击 */
#endif
} button_event_t;

/**
 * @brief 事件回调函数类型
 *
 * 在 @ref button_process 调用者上下文同步执行，每次调用至多
 * 触发一次。回调内只宜置标志 / 写事件槽，不得阻塞。
 *
 * @param[in,out] btn       按键实例指针
 * @param[in]     event     手势事件
 * @param[in]     user_data 初始化时透传的上下文指针，可为 NULL
 */
typedef void (*button_callback_t)(button_t * btn, button_event_t event, void * user_data);

/**
 * @brief 按键静态配置（用户定义为 const 对象，编译进 ROM）
 *
 * 时间单位一律毫秒。多实例可共享同一份配置。
 */
typedef struct
{
    button_callback_t callback;      /**< 事件回调，必填非 NULL */
    void * user_data;                /**< 透传上下文，可为 NULL */
    uint16_t debounce_press_ms;      /**< 按下消抖判定时间，0 表示不消抖 */
    uint16_t debounce_release_ms;    /**< 释放消抖判定时间，0 表示不消抖 */
    uint16_t click_min_ms;           /**< 有效点击最短持续时间，须非 0 且不大于 click_max_ms */
    uint16_t click_max_ms;           /**< 有效点击最长持续时间，须非 0 */
#if BUTTON_CFG_USE_DOUBLE_CLICK
    uint16_t double_gap_ms;          /**< 双击判定窗口，自第一次有效点击释放起算，须非 0 */
#endif
#if BUTTON_CFG_USE_LONG_PRESS
    uint16_t long_press_ms;          /**< 长按触发阈值，须非 0；双开关同开时须大于 click_max_ms */
#endif
} button_config_t;

/**
 * @brief 按键运行实例（由调用者分配，使用前须清零）
 *
 * 32 位平台 sizeof(button_t) == 16 字节。字段由库内部维护，
 * 用户不应直接读写。
 */
struct button_s
{
    const button_config_t * config;  /**< 绑定的静态配置，NULL 表示未初始化 */
    uint32_t ts;                     /**< 手势计时锚点：按下起点 / 双击窗口起点 */
    uint32_t deb_ts;                 /**< 消抖候选沿起点（与手势锚点分离，防毛刺污染计时） */
    uint8_t state;                   /**< 内部状态机状态 */
    uint8_t raw_prev;                /**< 上次原始电平（0 / 1） */
    uint8_t stable;                  /**< 消抖后电平（0 / 1） */
};

/* ══════════════════════════════════════════════════════════════════════════
 *  便利宏
 * ══════════════════════════════════════════════════════════════════════════ */

/**
 * @brief 默认配置初始化宏（时间参数取 button_conf.h 默认值）
 *
 * @param[in] cb 事件回调，必填非 NULL
 * @param[in] ud 透传上下文，可为 NULL
 *
 * @par 示例
 * @code
 * static const button_config_t s_cfg = BUTTON_CONFIG_DEFAULT(on_button, NULL);
 * @endcode
 */
#if BUTTON_CFG_USE_DOUBLE_CLICK && BUTTON_CFG_USE_LONG_PRESS
#define BUTTON_CONFIG_DEFAULT(cb, ud)                          \
    {                                                          \
        .callback            = (cb),                           \
        .user_data           = (ud),                           \
        .debounce_press_ms   = BUTTON_CFG_DEBOUNCE_PRESS_MS,   \
        .debounce_release_ms = BUTTON_CFG_DEBOUNCE_RELEASE_MS, \
        .click_min_ms        = BUTTON_CFG_CLICK_MIN_MS,        \
        .click_max_ms        = BUTTON_CFG_CLICK_MAX_MS,        \
        .double_gap_ms       = BUTTON_CFG_DOUBLE_GAP_MS,       \
        .long_press_ms       = BUTTON_CFG_LONG_PRESS_MS        \
    }
#elif BUTTON_CFG_USE_DOUBLE_CLICK
#define BUTTON_CONFIG_DEFAULT(cb, ud)                          \
    {                                                          \
        .callback            = (cb),                           \
        .user_data           = (ud),                           \
        .debounce_press_ms   = BUTTON_CFG_DEBOUNCE_PRESS_MS,   \
        .debounce_release_ms = BUTTON_CFG_DEBOUNCE_RELEASE_MS, \
        .click_min_ms        = BUTTON_CFG_CLICK_MIN_MS,        \
        .click_max_ms        = BUTTON_CFG_CLICK_MAX_MS,        \
        .double_gap_ms       = BUTTON_CFG_DOUBLE_GAP_MS        \
    }
#elif BUTTON_CFG_USE_LONG_PRESS
#define BUTTON_CONFIG_DEFAULT(cb, ud)                          \
    {                                                          \
        .callback            = (cb),                           \
        .user_data           = (ud),                           \
        .debounce_press_ms   = BUTTON_CFG_DEBOUNCE_PRESS_MS,   \
        .debounce_release_ms = BUTTON_CFG_DEBOUNCE_RELEASE_MS, \
        .click_min_ms        = BUTTON_CFG_CLICK_MIN_MS,        \
        .click_max_ms        = BUTTON_CFG_CLICK_MAX_MS,        \
        .long_press_ms       = BUTTON_CFG_LONG_PRESS_MS        \
    }
#else
#define BUTTON_CONFIG_DEFAULT(cb, ud)                          \
    {                                                          \
        .callback            = (cb),                           \
        .user_data           = (ud),                           \
        .debounce_press_ms   = BUTTON_CFG_DEBOUNCE_PRESS_MS,   \
        .debounce_release_ms = BUTTON_CFG_DEBOUNCE_RELEASE_MS, \
        .click_min_ms        = BUTTON_CFG_CLICK_MIN_MS,        \
        .click_max_ms        = BUTTON_CFG_CLICK_MAX_MS         \
    }
#endif

/* ══════════════════════════════════════════════════════════════════════════
 *  公共 API
 * ══════════════════════════════════════════════════════════════════════════ */

/**
 * @brief 初始化按键实例
 *
 * 绑定静态配置并复位状态机。初始化后进入上电保护：若按键已
 * 按住，须先等到一次消抖确认的释放才开始识别。重复调用即复位。
 *
 * @param[out] btn    按键实例指针，使用前须清零
 * @param[in]  config 静态配置指针，须在实例生命周期内保持有效
 *
 * @retval BUTTON_OK                 初始化成功
 * @retval BUTTON_ERR_NULL_PTR       btn / config / config->callback 为 NULL
 * @retval BUTTON_ERR_INVALID_CONFIG 时间参数非法：click_min_ms 或
 *         click_max_ms 为 0、click_min_ms > click_max_ms、双击窗口
 *         或长按阈值为 0、双开关同开时 long_press_ms <= click_max_ms
 */
button_status_t
button_init(button_t * btn, const button_config_t * config);

/**
 * @brief 周期喂入电平并推进手势识别
 *
 * 由调用者在定时器钩子中周期调用（建议 5ms 量级，须远小于最短
 * 判定窗口）。先做时间戳消抖，再推进状态机；事件经配置的回调
 * 同步上报，每次调用至多一次回调。
 *
 * @param[in,out] btn     按键实例指针
 * @param[in]     pressed 逻辑电平，true = 按下（active-low 按键由
 *                        调用者映射，库不关心极性）
 * @param[in]     now_ms  调用者毫秒时基，允许任意间隔与回绕
 *
 * @retval BUTTON_OK                  处理成功（无论是否产生事件）
 * @retval BUTTON_ERR_NULL_PTR        btn 为 NULL
 * @retval BUTTON_ERR_NOT_INITIALIZED 实例未绑定有效配置
 */
button_status_t
button_process(button_t * btn, bool pressed, uint32_t now_ms);

#ifdef __cplusplus
}
#endif

#endif /* BUTTON_H */