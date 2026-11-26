/**
 * @file    button.c
 * @brief   单按键事件库核心实现
 * @author  Maiooo
 * @version 1.0.0
 * @date    2026-11-13
 *
 * @details
 * 实现要点：
 * - 时间戳消抖：原始电平跳变即重启消抖计时，连续稳定满阈值才
 *   确认边沿；按下 / 释放分别使用各自的消抖时间
 * - 双锚点分离：消抖锚点 deb_ts 与手势锚点 ts 独立，按住中的
 *   释放毛刺只重启消抖计时，不影响长按 / 点击计时
 * - 手势锚点 ts 完全由状态机管理（按下起点 / 双击窗口起点），
 *   消抖只产出确认沿，不写 ts
 * - 全部时间判定采用无符号差值比较，毫秒时基回绕安全；采样
 *   间隔变大时按真实时间差一拍推进，不逐周期补帧
 * - 长按一次性由 LONG_HOLD 状态编码，无需额外标志位
 * - 先更新状态、回调永远是分支最后一步（button_emit 尾调用），
 *   每次 button_process 至多触发一次回调
 *
 * @note 仅依赖自身头文件与 C99 固定宽度类型头，零平台代码。
 */

#include "button.h"

/* ══════════════════════════════════════════════════════════════════════════
 *  私有宏
 * ══════════════════════════════════════════════════════════════════════════ */

/** @brief 空指针检查，命中即返回指定错误码 */
#define BUTTON_ASSERT_PTR(ptr, ret)   \
    do                                \
    {                                 \
        if ((ptr) == NULL)            \
        {                             \
            return (ret);             \
        }                             \
    } while (0)

/* ══════════════════════════════════════════════════════════════════════════
 *  私有类型
 * ══════════════════════════════════════════════════════════════════════════ */

/**
 * @brief 内部状态机状态
 *
 * POWER_LOCK 为上电保护：假定初始按住，须先等到一次消抖确认的
 * 释放才进入 IDLE，避免上电按住误触发。
 */
typedef enum
{
    BUTTON_ST_POWER_LOCK = 0,   /**< 上电保护，等待首次释放 */
    BUTTON_ST_IDLE,             /**< 空闲，等待按下 */
    BUTTON_ST_PRESS1,           /**< 第一次按住，判定点击时长与长按 */
#if BUTTON_CFG_USE_DOUBLE_CLICK
    BUTTON_ST_WAIT2,            /**< 第一次有效点击已释放，等待双击窗口 */
    BUTTON_ST_PRESS2,           /**< 窗口内第二次按住 */
#endif
#if BUTTON_CFG_USE_LONG_PRESS
    BUTTON_ST_LONG_HOLD         /**< 长按已上报，等待释放（本次按住不再产生点击） */
#endif
} button_state_t;

/** @brief 消抖确认边沿 */
typedef enum
{
    BUTTON_EDGE_NONE = 0,   /**< 本拍无确认边沿 */
    BUTTON_EDGE_PRESS,      /**< 消抖确认按下 */
    BUTTON_EDGE_RELEASE     /**< 消抖确认释放 */
} button_edge_t;

/* ══════════════════════════════════════════════════════════════════════════
 *  私有函数
 * ══════════════════════════════════════════════════════════════════════════ */

/**
 * @brief 上报事件（分支尾调用，保证每次 process 至多一次回调）
 *
 * @param[in,out] btn   按键实例指针
 * @param[in]     event 手势事件
 */
static void
button_emit(button_t * btn, button_event_t event)
{
    btn->config->callback(btn, event, btn->config->user_data);
}

/**
 * @brief 时间戳消抖，产出本拍的确认边沿
 *
 * 原始电平跳变即重启消抖计时；原始电平连续稳定且与消抖后电平
 * 不同、稳定时长达到对应阈值时确认边沿。只写 stable / raw_prev /
 * deb_ts，不写手势锚点 ts。
 *
 * @param[in,out] btn     按键实例指针
 * @param[in]     level   本拍原始电平（0 / 1）
 * @param[in]     now_ms  本拍时刻（毫秒）
 *
 * @return 本拍确认边沿
 */
static button_edge_t
button_debounce(button_t * btn, uint8_t level, uint32_t now_ms)
{
    uint16_t threshold_ms;

    if (level != btn->raw_prev)
    {
        /* 任何原始跳变（含毛刺）都重启消抖计时 */
        btn->raw_prev = level;
        btn->deb_ts = now_ms;
        return BUTTON_EDGE_NONE;
    }

    if (level == btn->stable)
    {
        return BUTTON_EDGE_NONE;
    }

    threshold_ms = (level != 0u) ? btn->config->debounce_press_ms
                                 : btn->config->debounce_release_ms;
    if ((uint32_t)(now_ms - btn->deb_ts) < (uint32_t)threshold_ms)
    {
        return BUTTON_EDGE_NONE;
    }

    btn->stable = level;
    return (level != 0u) ? BUTTON_EDGE_PRESS : BUTTON_EDGE_RELEASE;
}

/* ══════════════════════════════════════════════════════════════════════════
 *  公共 API
 * ══════════════════════════════════════════════════════════════════════════ */

/**
 * @brief 初始化按键实例（详见 button.h 声明处文档）
 */
button_status_t
button_init(button_t * btn, const button_config_t * config)
{
    BUTTON_ASSERT_PTR(btn, BUTTON_ERR_NULL_PTR);
    BUTTON_ASSERT_PTR(config, BUTTON_ERR_NULL_PTR);
    BUTTON_ASSERT_PTR(config->callback, BUTTON_ERR_NULL_PTR);

    if ((config->click_min_ms == 0u) || (config->click_max_ms == 0u) ||
        (config->click_min_ms > config->click_max_ms))
    {
        return BUTTON_ERR_INVALID_CONFIG;
    }
#if BUTTON_CFG_USE_DOUBLE_CLICK
    if (config->double_gap_ms == 0u)
    {
        return BUTTON_ERR_INVALID_CONFIG;
    }
#endif
#if BUTTON_CFG_USE_LONG_PRESS
    if (config->long_press_ms == 0u)
    {
        return BUTTON_ERR_INVALID_CONFIG;
    }
#if BUTTON_CFG_USE_DOUBLE_CLICK
    /* 保证"第二次按住超限先结算单击、再降级判长按"的确定顺序 */
    if (config->long_press_ms <= config->click_max_ms)
    {
        return BUTTON_ERR_INVALID_CONFIG;
    }
#endif
#endif

    btn->config = config;
    btn->ts = 0u;
    btn->deb_ts = 0u;
    btn->state = (uint8_t)BUTTON_ST_POWER_LOCK;
    /* 假定初始按住：上电已按住时须先释放才开始识别 */
    btn->raw_prev = 1u;
    btn->stable = 1u;
    return BUTTON_OK;
}

/**
 * @brief 周期喂入电平并推进手势识别（详见 button.h 声明处文档）
 */
button_status_t
button_process(button_t * btn, bool pressed, uint32_t now_ms)
{
    button_edge_t edge;
    uint32_t duration_ms;

    BUTTON_ASSERT_PTR(btn, BUTTON_ERR_NULL_PTR);
    if (btn->config == NULL)
    {
        return BUTTON_ERR_NOT_INITIALIZED;
    }

    edge = button_debounce(btn, pressed ? 1u : 0u, now_ms);

    switch ((button_state_t)btn->state)
    {
        case BUTTON_ST_POWER_LOCK:
            if (btn->stable == 0u)
            {
                btn->state = (uint8_t)BUTTON_ST_IDLE;
            }
            break;

        case BUTTON_ST_IDLE:
            if (edge == BUTTON_EDGE_PRESS)
            {
                btn->ts = now_ms;
                btn->state = (uint8_t)BUTTON_ST_PRESS1;
            }
            break;

        case BUTTON_ST_PRESS1:
#if BUTTON_CFG_USE_LONG_PRESS
            if ((uint32_t)(now_ms - btn->ts) >= (uint32_t)btn->config->long_press_ms)
            {
                /* 进入 LONG_HOLD 即编码"已上报"，本次按住不再产生点击 */
                btn->state = (uint8_t)BUTTON_ST_LONG_HOLD;
                button_emit(btn, BUTTON_EVT_LONG_PRESS);
                break;
            }
#endif
            if (edge == BUTTON_EDGE_RELEASE)
            {
                duration_ms = (uint32_t)(now_ms - btn->ts);
                if ((duration_ms >= (uint32_t)btn->config->click_min_ms) &&
                    (duration_ms <= (uint32_t)btn->config->click_max_ms))
                {
#if BUTTON_CFG_USE_DOUBLE_CLICK
                    /* 有效点击：窗口从释放确认起算 */
                    btn->ts = now_ms;
                    btn->state = (uint8_t)BUTTON_ST_WAIT2;
#else
                    btn->state = (uint8_t)BUTTON_ST_IDLE;
                    button_emit(btn, BUTTON_EVT_SINGLE_CLICK);
#endif
                }
                else
                {
                    /* 时长越界：无效点击，无事件 */
                    btn->state = (uint8_t)BUTTON_ST_IDLE;
                }
            }
            break;

#if BUTTON_CFG_USE_DOUBLE_CLICK
        case BUTTON_ST_WAIT2:
            if ((uint32_t)(now_ms - btn->ts) >= (uint32_t)btn->config->double_gap_ms)
            {
                btn->state = (uint8_t)BUTTON_ST_IDLE;
                if (edge == BUTTON_EDGE_PRESS)
                {
                    /* 窗口超时与按下沿同拍：按 IDLE 规则续判，不丢按下 */
                    btn->ts = now_ms;
                    btn->state = (uint8_t)BUTTON_ST_PRESS1;
                }
                button_emit(btn, BUTTON_EVT_SINGLE_CLICK);
                break;
            }
            if (edge == BUTTON_EDGE_PRESS)
            {
                btn->ts = now_ms;
                btn->state = (uint8_t)BUTTON_ST_PRESS2;
            }
            break;

        case BUTTON_ST_PRESS2:
            if ((uint32_t)(now_ms - btn->ts) > (uint32_t)btn->config->click_max_ms)
            {
                /* 第二次按住超限：先结算第一次单击，ts 保留降级回
                 * PRESS1，继续按住可正常判长按（init 已保证
                 * long_press_ms > click_max_ms，判定顺序确定） */
                btn->state = (uint8_t)BUTTON_ST_PRESS1;
                button_emit(btn, BUTTON_EVT_SINGLE_CLICK);
                break;
            }
            if (edge == BUTTON_EDGE_RELEASE)
            {
                duration_ms = (uint32_t)(now_ms - btn->ts);
                btn->state = (uint8_t)BUTTON_ST_IDLE;
                if (duration_ms >= (uint32_t)btn->config->click_min_ms)
                {
                    button_emit(btn, BUTTON_EVT_DOUBLE_CLICK);
                }
                else
                {
                    /* 第二次太短：结算第一次单击 */
                    button_emit(btn, BUTTON_EVT_SINGLE_CLICK);
                }
            }
            break;
#endif

#if BUTTON_CFG_USE_LONG_PRESS
        case BUTTON_ST_LONG_HOLD:
            if (edge == BUTTON_EDGE_RELEASE)
            {
                /* 长按后释放不产生点击 */
                btn->state = (uint8_t)BUTTON_ST_IDLE;
            }
            break;
#endif

        default:
            /* 状态值被外部破坏时回到上电保护，重新建立识别 */
            btn->state = (uint8_t)BUTTON_ST_POWER_LOCK;
            break;
    }

    return BUTTON_OK;
}