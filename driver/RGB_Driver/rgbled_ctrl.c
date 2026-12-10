/**
 * @file    rgbled_ctrl.c
 * @brief   RGB 灯库通讯命令分发实现（无协议层）
 * @details 应用解析 BLE/UART/USB 帧后填 rgbled_cmd_t 调用 rgbled_ctrl_exec()。
 *          本模块把通用参数映射到各特效 params 结构体（存储于 ctrl 内部
 *          联合体），经 rgbled_set_effect() 注册；有状态特效自动挂接 work
 *          缓冲并复位状态。返回码即 ACK 结果，不触发 show。
 * @note    仅在 RGBLED_ENABLE_CTRL=1 且 RGBLED_ENABLE_EFFECTS=1 时参与编译。
 *          全部 API 线程上下文，禁 ISR；无 malloc/浮点/静态可变状态。
 * @author  Maiooo
 * @version 1.2.0
 * @date    2026-11-27
 */

#include "rgbled.h"

#include <string.h>

#if RGBLED_ENABLE_CTRL && RGBLED_ENABLE_EFFECTS

/* ══════════════════════════════════════════════════════════════════════════
 * 私有：通用参数 → 特效 params 映射并注册
 * ══════════════════════════════════════════════════════════════════════════ */

/**
 * @brief   按命令 effect_id 构建 params 并注册特效。
 * @details 被裁剪 ID（注册表查不到）返回 NOT_SUPPORTED；有状态特效 work
 *          不足返回 ERR_PARAM。注册成功后记录 current_id/current_fn 供
 *          GET_STATUS 与外部 set_effect 检测使用。
 * @param   ctrl  已初始化控制实例。
 * @param   cmd   SET_EFFECT 命令。
 * @return  注册结果码。
 */
static rgbled_result_t rgbled_ctrl_set_effect(rgbled_ctrl_t *ctrl,
                                              const rgbled_cmd_t *cmd)
{
    rgbled_dev_t *dev = ctrl->dev;
    rgbled_effect_fn_t fn;
    void *ctx = NULL;
    rgbled_result_t result;

    /* 先校验设备，避免参数已写进 union 才发现注册会失败（污染旧 ctx）。 */
    if (dev == NULL)
    {
        return RGBLED_ERR_PARAM;
    }
    if (dev->initialized == 0U)
    {
        return RGBLED_ERR_NOT_READY;
    }

    fn = rgbled_effect_find((rgbled_effect_id_t)cmd->effect_id);
    if (fn == NULL)
    {
        return RGBLED_ERR_NOT_SUPPORTED;
    }

    switch (cmd->effect_id)
    {
#if RGBLED_ENABLE_EFFECT_STATIC
    case RGBLED_EFFECT_STATIC:
        ctrl->p.static_color = cmd->color1;
        ctx = &ctrl->p.static_color;
        break;
#endif
#if RGBLED_ENABLE_EFFECT_BREATHE
    case RGBLED_EFFECT_BREATHE:
        memset(&ctrl->p.breathe, 0, sizeof(ctrl->p.breathe));
        ctrl->p.breathe.color = cmd->color1;
        ctrl->p.breathe.period_ms = cmd->speed_ms;
        ctx = &ctrl->p.breathe;
        break;
#endif
#if RGBLED_ENABLE_EFFECT_RAINBOW && RGBLED_ENABLE_HSV
    case RGBLED_EFFECT_RAINBOW:
        ctrl->p.rainbow.step_ms = cmd->speed_ms;
        ctx = &ctrl->p.rainbow;
        break;
#endif
#if RGBLED_ENABLE_EFFECT_WIPE
    case RGBLED_EFFECT_WIPE:
        ctrl->p.wipe.color1 = cmd->color1;
        ctrl->p.wipe.color2 = cmd->color2;
        ctrl->p.wipe.step_ms = cmd->speed_ms;
        ctx = &ctrl->p.wipe;
        break;
#endif
#if RGBLED_ENABLE_EFFECT_CHASE
    case RGBLED_EFFECT_CHASE:
        ctrl->p.chase.color1 = cmd->color1;
        ctrl->p.chase.color2 = cmd->color2;
        ctrl->p.chase.step_ms = cmd->speed_ms;
        ctrl->p.chase.size = cmd->extra;
        ctx = &ctrl->p.chase;
        break;
#endif
#if RGBLED_ENABLE_EFFECT_THEATER
    case RGBLED_EFFECT_THEATER:
        ctrl->p.theater.color1 = cmd->color1;
        ctrl->p.theater.color2 = cmd->color2;
        ctrl->p.theater.step_ms = cmd->speed_ms;
        ctx = &ctrl->p.theater;
        break;
#endif
#if RGBLED_ENABLE_EFFECT_SCANNER
    case RGBLED_EFFECT_SCANNER:
        if ((ctrl->work == NULL) || (ctrl->work_size < dev->count))
        {
            return RGBLED_ERR_PARAM;
        }
        memset(&ctrl->p.scanner, 0, sizeof(ctrl->p.scanner));
        ctrl->p.scanner.color = cmd->color1;
        ctrl->p.scanner.step_ms = cmd->speed_ms;
        ctrl->p.scanner.decay = cmd->extra;
        ctrl->p.scanner.work = ctrl->work;
        ctx = &ctrl->p.scanner;
        break;
#endif
#if RGBLED_ENABLE_EFFECT_COMET
    case RGBLED_EFFECT_COMET:
        if ((ctrl->work == NULL) || (ctrl->work_size < dev->count))
        {
            return RGBLED_ERR_PARAM;
        }
        memset(&ctrl->p.comet, 0, sizeof(ctrl->p.comet));
        ctrl->p.comet.color = cmd->color1;
        ctrl->p.comet.step_ms = cmd->speed_ms;
        ctrl->p.comet.comets = cmd->extra;
        ctrl->p.comet.work = ctrl->work;
        ctx = &ctrl->p.comet;
        break;
#endif
#if RGBLED_ENABLE_EFFECT_TWINKLE
    case RGBLED_EFFECT_TWINKLE:
        if ((ctrl->work == NULL) || (ctrl->work_size < dev->count))
        {
            return RGBLED_ERR_PARAM;
        }
        memset(&ctrl->p.twinkle, 0, sizeof(ctrl->p.twinkle));
        ctrl->p.twinkle.color = cmd->color1;
        ctrl->p.twinkle.step_ms = cmd->speed_ms;
        ctrl->p.twinkle.density = cmd->extra;
        ctrl->p.twinkle.work = ctrl->work;
        ctx = &ctrl->p.twinkle;
        break;
#endif
#if RGBLED_ENABLE_EFFECT_TWINKLE_FADE
    case RGBLED_EFFECT_TWINKLE_FADE:
        if ((ctrl->work == NULL) || (ctrl->work_size < dev->count))
        {
            return RGBLED_ERR_PARAM;
        }
        memset(&ctrl->p.twinkle_fade, 0, sizeof(ctrl->p.twinkle_fade));
        ctrl->p.twinkle_fade.step_ms = cmd->speed_ms;
        ctrl->p.twinkle_fade.density = cmd->extra;
        ctrl->p.twinkle_fade.work = ctrl->work;
        ctx = &ctrl->p.twinkle_fade;
        break;
#endif
#if RGBLED_ENABLE_EFFECT_BLINK
    case RGBLED_EFFECT_BLINK:
        ctrl->p.blink.color1 = cmd->color1;
        ctrl->p.blink.color2 = cmd->color2;
        ctrl->p.blink.period_ms = cmd->speed_ms;
        ctx = &ctrl->p.blink;
        break;
#endif
#if RGBLED_ENABLE_EFFECT_STROBE
    case RGBLED_EFFECT_STROBE:
        memset(&ctrl->p.strobe, 0, sizeof(ctrl->p.strobe));
        ctrl->p.strobe.color = cmd->color1;
        ctrl->p.strobe.on_ms = cmd->speed_ms;
        ctx = &ctrl->p.strobe;
        break;
#endif
#if RGBLED_ENABLE_EFFECT_RUNNING
    case RGBLED_EFFECT_RUNNING:
        ctrl->p.running.color = cmd->color1;
        ctrl->p.running.period_ms = cmd->speed_ms;
        ctrl->p.running.width = cmd->extra;
        ctx = &ctrl->p.running;
        break;
#endif
#if RGBLED_ENABLE_EFFECT_GRADIENT
    case RGBLED_EFFECT_GRADIENT:
        ctrl->p.gradient.color1 = cmd->color1;
        ctrl->p.gradient.color2 = cmd->color2;
        ctrl->p.gradient.shift_ms = cmd->speed_ms;
        ctx = &ctrl->p.gradient;
        break;
#endif
#if RGBLED_ENABLE_EFFECT_FADE
    case RGBLED_EFFECT_FADE:
        ctrl->p.fade.color1 = cmd->color1;
        ctrl->p.fade.color2 = cmd->color2;
        ctrl->p.fade.period_ms = cmd->speed_ms;
        ctx = &ctrl->p.fade;
        break;
#endif
#if RGBLED_ENABLE_EFFECT_FIRE
    case RGBLED_EFFECT_FIRE:
        if ((ctrl->work == NULL) || (ctrl->work_size < dev->count))
        {
            return RGBLED_ERR_PARAM;
        }
        memset(&ctrl->p.fire, 0, sizeof(ctrl->p.fire));
        ctrl->p.fire.step_ms = cmd->speed_ms;
        ctrl->p.fire.sparking = cmd->extra;
        ctrl->p.fire.work = ctrl->work;
        ctx = &ctrl->p.fire;
        break;
#endif
#if RGBLED_ENABLE_EFFECT_RAINBOW_CHASE && RGBLED_ENABLE_HSV
    case RGBLED_EFFECT_RAINBOW_CHASE:
        ctrl->p.rainbow_chase.step_ms = cmd->speed_ms;
        ctx = &ctrl->p.rainbow_chase;
        break;
#endif
    default:
        return RGBLED_ERR_NOT_SUPPORTED;
    }

    result = rgbled_set_effect(dev, fn, ctx);
    if (result == RGBLED_OK)
    {
        ctrl->current_id = cmd->effect_id;
        ctrl->current_fn = fn;
    }
    return result;
}

/* ══════════════════════════════════════════════════════════════════════════
 * 公共 API
 * ══════════════════════════════════════════════════════════════════════════ */

rgbled_result_t rgbled_ctrl_init(rgbled_ctrl_t *ctrl, rgbled_dev_t *dev,
                                 uint8_t *work, uint16_t work_size)
{
    if ((ctrl == NULL) || (dev == NULL))
    {
        return RGBLED_ERR_PARAM;
    }
    if (dev->initialized == 0U)
    {
        return RGBLED_ERR_NOT_READY;
    }
    ctrl->dev = dev;
    ctrl->work = work;
    ctrl->work_size = work_size;
    ctrl->current_id = (uint8_t)RGBLED_EFFECT_CUSTOM;
    ctrl->current_fn = NULL;
    memset(&ctrl->p, 0, sizeof(ctrl->p));
    ctrl->initialized = 1U;
    return RGBLED_OK;
}

rgbled_result_t rgbled_ctrl_deinit(rgbled_ctrl_t *ctrl)
{
    if (ctrl == NULL)
    {
        return RGBLED_ERR_PARAM;
    }
    ctrl->initialized = 0U;
    ctrl->dev = NULL;
    ctrl->current_fn = NULL;
    ctrl->current_id = (uint8_t)RGBLED_EFFECT_CUSTOM;
    return RGBLED_OK;
}

rgbled_result_t rgbled_ctrl_exec(rgbled_ctrl_t *ctrl, const rgbled_cmd_t *cmd,
                                 rgbled_status_t *status)
{
    rgbled_dev_t *dev;
    rgbled_result_t result;

    if ((ctrl == NULL) || (cmd == NULL))
    {
        return RGBLED_ERR_PARAM;
    }
    if (ctrl->initialized == 0U)
    {
        return RGBLED_ERR_NOT_READY;
    }
    dev = ctrl->dev;

    switch (cmd->cmd)
    {
    case RGBLED_CMD_SET_EFFECT:
        return rgbled_ctrl_set_effect(ctrl, cmd);

    case RGBLED_CMD_SET_BRIGHTNESS:
        return rgbled_set_brightness(dev, cmd->brightness);

    case RGBLED_CMD_SET_COLOR:
        return rgbled_fill(dev, cmd->color1);

    case RGBLED_CMD_STOP:
        result = rgbled_stop_effect(dev);
        ctrl->current_id = (uint8_t)RGBLED_EFFECT_CUSTOM;
        ctrl->current_fn = NULL;
        return result;

    case RGBLED_CMD_GET_STATUS:
        if (status == NULL)
        {
            return RGBLED_ERR_PARAM;
        }
        if (dev->initialized == 0U)
        {
            return RGBLED_ERR_NOT_READY;
        }
        status->brightness = dev->brightness;
        status->count = dev->count;
        status->effect_enabled = dev->effect_enabled;
        if ((dev->effect_enabled != 0U) && (ctrl->current_fn != NULL) &&
            (dev->effect == ctrl->current_fn))
        {
            status->effect_id = ctrl->current_id;
        }
        else
        {
            status->effect_id = (uint8_t)RGBLED_EFFECT_CUSTOM;
        }
        return RGBLED_OK;

    default:
        return RGBLED_ERR_PARAM;
    }
}

#endif /* RGBLED_ENABLE_CTRL && RGBLED_ENABLE_EFFECTS */