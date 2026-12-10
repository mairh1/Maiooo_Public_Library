/**
 * @file    rgbled_ctrl.h
 * @brief   RGB 灯库通讯命令分发模块（无协议层）
 * @details 本文件由 rgbled.h 在 RGBLED_ENABLE_CTRL=1 且 RGBLED_ENABLE_EFFECTS=1
 *          时自动包含。应用自行解析 BLE/UART/USB 帧后填充 rgbled_cmd_t，
 *          调用 rgbled_ctrl_exec() 执行；返回码即 ACK 结果，由应用按自己的
 *          响应帧格式回传。库不做帧解析、不持有 tx 回调、不触发 show
 *          （刷新仍由应用主循环 rgbled_update()+rgbled_show() 驱动）。
 *
 *          通用参数映射（rgbled_cmd_t → 各特效 params）：
 *          - color1 → 主色；color2 → 副色（双色特效）。
 *          - speed_ms → step_ms / period_ms / shift_ms / on_ms（0=特效默认）；
 *            strobe 的 off_ms 不由命令配置，固定用特效默认（950）。
 *          - extra 按特效取用：chase→size，scanner→decay，comet→comets，
 *            twinkle/twinkle_fade→density，running→width，fire→sparking；
 *            其余特效忽略 extra。
 *          - 有状态特效（scanner/comet/twinkle/twinkle_fade/fire）需要 work
 *            缓冲：在 rgbled_ctrl_init() 时提供 >= count 字节，切换时自动
 *            挂接并复位状态；work 不足返回 RGBLED_ERR_PARAM。
 *          - SET_COLOR 只填充像素缓冲；若特效仍在运行，下一帧会被特效
 *            覆盖，需要静态色时先发 STOP。
 *
 * @note    全部 API 线程上下文，禁 ISR（应用 ISR→环形缓冲→主循环解析→exec）。
 *          多实例 = 多个 rgbled_ctrl_t 各绑一个 dev，应用按地址路由。
 * @author  Maiooo
 * @version 1.2.0
 * @date    2026-11-27
 */

#ifndef RGBLED_CTRL_H
#define RGBLED_CTRL_H

/* 本文件假定 rgbled.h 已提供核心类型，且 rgbled_effects.h 已提供
 * rgbled_effect_id_t 与各特效 params 结构体。 */

#ifdef __cplusplus
extern "C"
{
#endif

/* ══════════════════════════════════════════════════════════════════════════
 * 命令与状态类型
 * ══════════════════════════════════════════════════════════════════════════ */

typedef enum
{
    RGBLED_CMD_SET_EFFECT     = 0,  /**< 切换特效（effect_id + 通用参数） */
    RGBLED_CMD_SET_BRIGHTNESS = 1,  /**< 设置全局亮度（brightness） */
    RGBLED_CMD_SET_COLOR      = 2,  /**< 静态填充颜色（color1） */
    RGBLED_CMD_STOP           = 3,  /**< 停止并解绑特效 */
    RGBLED_CMD_GET_STATUS     = 4   /**< 查询状态（输出 rgbled_status_t） */
} rgbled_cmd_id_t;

/**
 * @brief 命令 packet，由应用解析传输帧后填充。
 * @note  各命令只取用相关字段，其余可置 0。
 */
typedef struct
{
    uint8_t        cmd;         /**< 命令 ID（rgbled_cmd_id_t） */
    uint8_t        effect_id;   /**< SET_EFFECT：目标特效固定 ID */
    rgbled_color_t color1;      /**< 主色 / SET_COLOR 填充色 */
    rgbled_color_t color2;      /**< 副色（双色特效） */
    uint16_t       speed_ms;    /**< 速度（毫秒），0 = 特效默认 */
    uint8_t        extra;       /**< 特效附加参数（size/decay/comets/density/width/sparking） */
    uint8_t        brightness;  /**< SET_BRIGHTNESS：亮度 0~255 */
} rgbled_cmd_t;

/** @brief GET_STATUS 输出状态。 */
typedef struct
{
    uint8_t  effect_id;       /**< 当前特效 ID；用户回调/已停止时为 RGBLED_EFFECT_CUSTOM */
    uint8_t  brightness;      /**< 当前全局亮度 */
    uint16_t count;           /**< 灯珠数量 */
    uint8_t  effect_enabled;  /**< 特效是否运行中 */
} rgbled_status_t;

/**
 * @brief 通讯控制实例，由调用方分配（库零静态 RAM）。
 * @note  params 联合体容纳所有已编译特效的参数结构体；work 缓冲由调用方
 *        提供。内部字段勿手动修改。
 */
typedef struct
{
    rgbled_dev_t      *dev;          /**< 绑定的设备实例 */
    uint8_t            current_id;   /**< 当前经 ctrl 注册的特效 ID */
    rgbled_effect_fn_t current_fn;   /**< 当前经 ctrl 注册的回调（用于检测外部 set_effect） */
    uint8_t           *work;         /**< 有状态特效工作缓冲（>= count 字节） */
    uint16_t           work_size;    /**< work 缓冲容量 */
    uint8_t            initialized;  /**< init 成功标志 */

    /** @brief 特效参数存储（切换时复用，避免动态分配）。 */
    union
    {
        uint8_t dummy;   /**< 保证联合体非空（全部特效裁剪时） */
#if RGBLED_ENABLE_EFFECT_STATIC
        rgbled_color_t static_color;
#endif
#if RGBLED_ENABLE_EFFECT_BREATHE
        rgbled_breathe_params_t breathe;
#endif
#if RGBLED_ENABLE_EFFECT_RAINBOW && RGBLED_ENABLE_HSV
        rgbled_rainbow_params_t rainbow;
#endif
#if RGBLED_ENABLE_EFFECT_WIPE
        rgbled_wipe_params_t wipe;
#endif
#if RGBLED_ENABLE_EFFECT_CHASE
        rgbled_chase_params_t chase;
#endif
#if RGBLED_ENABLE_EFFECT_THEATER
        rgbled_theater_params_t theater;
#endif
#if RGBLED_ENABLE_EFFECT_SCANNER
        rgbled_scanner_params_t scanner;
#endif
#if RGBLED_ENABLE_EFFECT_COMET
        rgbled_comet_params_t comet;
#endif
#if RGBLED_ENABLE_EFFECT_TWINKLE
        rgbled_twinkle_params_t twinkle;
#endif
#if RGBLED_ENABLE_EFFECT_TWINKLE_FADE
        rgbled_twinkle_fade_params_t twinkle_fade;
#endif
#if RGBLED_ENABLE_EFFECT_BLINK
        rgbled_blink_params_t blink;
#endif
#if RGBLED_ENABLE_EFFECT_STROBE
        rgbled_strobe_params_t strobe;
#endif
#if RGBLED_ENABLE_EFFECT_RUNNING
        rgbled_running_params_t running;
#endif
#if RGBLED_ENABLE_EFFECT_GRADIENT
        rgbled_gradient_params_t gradient;
#endif
#if RGBLED_ENABLE_EFFECT_FADE
        rgbled_fade_params_t fade;
#endif
#if RGBLED_ENABLE_EFFECT_FIRE
        rgbled_fire_params_t fire;
#endif
#if RGBLED_ENABLE_EFFECT_RAINBOW_CHASE && RGBLED_ENABLE_HSV
        rgbled_rainbow_chase_params_t rainbow_chase;
#endif
    } p;
} rgbled_ctrl_t;

/* ══════════════════════════════════════════════════════════════════════════
 * 公共 API
 * ══════════════════════════════════════════════════════════════════════════ */

/**
 * @brief   初始化控制实例并绑定设备与工作缓冲。
 * @details 重复调用即换绑设备并复位内部参数存储。work 仅供有状态特效使用，
 *          只用无状态特效时可为 NULL（work_size=0）。
 * @param   ctrl       控制实例，由调用方分配。
 * @param   dev        已初始化的设备实例。
 * @param   work       有状态特效工作缓冲（>= dev->count 字节），可为 NULL。
 * @param   work_size  work 缓冲容量（字节）。
 * @retval  RGBLED_OK          初始化成功。
 * @retval  RGBLED_ERR_PARAM   ctrl/dev 为 NULL。
 * @retval  RGBLED_ERR_NOT_READY  dev 未初始化。
 */
rgbled_result_t rgbled_ctrl_init(rgbled_ctrl_t *ctrl, rgbled_dev_t *dev,
                                 uint8_t *work, uint16_t work_size);

/**
 * @brief   复位控制实例（解绑设备，不清像素缓冲、不操作硬件）。
 * @param   ctrl  控制实例。
 * @retval  RGBLED_OK        已复位。
 * @retval  RGBLED_ERR_PARAM  ctrl 为 NULL。
 */
rgbled_result_t rgbled_ctrl_deinit(rgbled_ctrl_t *ctrl);

/**
 * @brief   执行一条命令（应用解析帧后调用）。
 * @details 返回码即 ACK 结果，应用据此回传响应帧。本函数不触发 rgbled_show()。
 *          GET_STATUS 以外的命令忽略 status（可为 NULL）；GET_STATUS 要求
 *          status 非 NULL。被裁剪的特效 ID 返回 RGBLED_ERR_NOT_SUPPORTED。
 * @param   ctrl    已初始化的控制实例。
 * @param   cmd     命令 packet。
 * @param   status  GET_STATUS 输出，其它命令可为 NULL。
 * @retval  RGBLED_OK             执行成功。
 * @retval  RGBLED_ERR_PARAM       ctrl/cmd 为 NULL，或 GET_STATUS 缺 status，
 *                                 或有状态特效 work 不足，或命令 ID 非法。
 * @retval  RGBLED_ERR_NOT_READY   ctrl 未初始化或 dev 未初始化。
 * @retval  RGBLED_ERR_NOT_SUPPORTED  特效 ID 被裁剪。
 * @retval  （其它）              透传底层核心 API 的返回码。
 */
rgbled_result_t rgbled_ctrl_exec(rgbled_ctrl_t *ctrl, const rgbled_cmd_t *cmd,
                                 rgbled_status_t *status);

#ifdef __cplusplus
}
#endif

#endif /* RGBLED_CTRL_H */