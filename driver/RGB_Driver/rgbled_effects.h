/**
 * @file    rgbled_effects.h
 * @brief   RGB 灯库内置特效参数类型、特效 ID 与扩展特效声明
 * @details 本文件由 rgbled.h 在 RGBLED_ENABLE_EFFECTS=1 时自动包含，
 *          应用只需 #include "rgbled.h"。所有特效共用回调签名
 *          rgbled_effect_fn_t，经 rgbled_set_effect() 注册；每个特效
 *          定义自己的参数结构体作为 effect_ctx（方案 A）。
 *
 *          参数约定：
 *          - 颜色分量 0~255；速度统一毫秒（uint16_t），字段值 0 表示
 *            使用该特效的内置默认值（各结构体注释标明）。
 *          - 无状态特效：ctx 可为 NULL（用默认参数），或指向对应 params。
 *          - 有状态特效（scanner/comet/twinkle/twinkle_fade/fire）：ctx
 *            必须指向 params，且 params.work 须指向调用方提供的 >= count
 *            字节缓冲；params 整体由调用方零初始化（= {0}），首帧自动
 *            清零 work 并播种。库不持有静态可变状态。
 *          - 特效 ID 为固定枚举值，裁剪某特效不会使其余 ID 移位。
 *
 * @note    被 conf 裁剪的特效，其参数结构体、声明与实现一并消失。
 *          RAINBOW / RAINBOW_CHASE 依赖 RGBLED_ENABLE_HSV。
 * @author  Maiooo
 * @version 1.2.0
 * @date    2026-11-27
 */

#ifndef RGBLED_EFFECTS_H
#define RGBLED_EFFECTS_H

/* 本文件假定 rgbled.h 已提供 rgbled_dev_t / rgbled_color_t /
 * rgbled_hsv_t / rgbled_result_t / rgbled_effect_fn_t 等类型。 */

#ifdef __cplusplus
extern "C"
{
#endif

/* ══════════════════════════════════════════════════════════════════════════
 * 特效 ID（固定值，裁剪不移位）
 * ══════════════════════════════════════════════════════════════════════════ */

typedef enum
{
    RGBLED_EFFECT_STATIC         = 0,   /**< 静态单色 */
    RGBLED_EFFECT_BREATHE        = 1,   /**< 呼吸（注册表指向可调周期入口） */
    RGBLED_EFFECT_RAINBOW        = 2,   /**< 流动彩虹（依赖 HSV） */
    RGBLED_EFFECT_WIPE           = 3,   /**< 双色乒乓流水填充 */
    RGBLED_EFFECT_CHASE          = 4,   /**< 色块追逐 */
    RGBLED_EFFECT_THEATER        = 5,   /**< 跑马灯 */
    RGBLED_EFFECT_SCANNER        = 6,   /**< 来回扫描 + 余晖（有状态） */
    RGBLED_EFFECT_COMET          = 7,   /**< 彗星拖尾（有状态） */
    RGBLED_EFFECT_TWINKLE        = 8,   /**< 固定色随机星闪（有状态） */
    RGBLED_EFFECT_TWINKLE_FADE   = 9,   /**< 随机彩色星闪淡出（有状态） */
    RGBLED_EFFECT_BLINK          = 10,  /**< 双色交替闪变 */
    RGBLED_EFFECT_STROBE         = 11,  /**< 爆闪 */
    RGBLED_EFFECT_RUNNING        = 12,  /**< 正弦波浪运行灯 */
    RGBLED_EFFECT_GRADIENT       = 13,  /**< 双色渐变 */
    RGBLED_EFFECT_FADE           = 14,  /**< 双色交叉往返渐变 */
    RGBLED_EFFECT_FIRE           = 15,  /**< 火焰（有状态） */
    RGBLED_EFFECT_RAINBOW_CHASE  = 16,  /**< 彩虹跑马（依赖 HSV） */
    RGBLED_EFFECT_CUSTOM         = 255  /**< 用户自定义回调 / 未知（仅状态上报） */
} rgbled_effect_id_t;

/* ══════════════════════════════════════════════════════════════════════════
 * 参数结构体
 * ══════════════════════════════════════════════════════════════════════════ */

#if RGBLED_ENABLE_EFFECT_BREATHE
/**
 * @brief 呼吸特效参数（供 rgbled_effect_breathe_ex 使用）。
 * @note  legacy 入口 rgbled_effect_breathe 仍接收 rgbled_color_t*（固定 2s），
 *        本结构体用于可调周期入口，二者并存以保证旧代码零破坏。
 */
typedef struct
{
    rgbled_color_t color;      /**< 基准颜色 */
    uint16_t       period_ms;  /**< 完整呼吸周期 ms，0 = 默认 2000 */
} rgbled_breathe_params_t;
#endif

#if RGBLED_ENABLE_EFFECT_RAINBOW && RGBLED_ENABLE_HSV
/** @brief 流动彩虹参数。ctx=NULL 等价 step_ms=20（与 legacy 行为一致）。 */
typedef struct
{
    uint16_t step_ms;          /**< 每色相步进 ms，0 = 默认 20 */
} rgbled_rainbow_params_t;
#endif

#if RGBLED_ENABLE_EFFECT_WIPE
/** @brief 双色乒乓流水填充参数（无状态）。 */
typedef struct
{
    rgbled_color_t color1;     /**< 正向填充色 */
    rgbled_color_t color2;     /**< 反向填充色 / 背景色 */
    uint16_t       step_ms;    /**< 每颗灯 ms，0 = 默认 30 */
} rgbled_wipe_params_t;
#endif

#if RGBLED_ENABLE_EFFECT_CHASE
/** @brief 色块追逐参数（无状态）。 */
typedef struct
{
    rgbled_color_t color1;     /**< 移动色块颜色 */
    rgbled_color_t color2;     /**< 背景颜色 */
    uint16_t       step_ms;    /**< 每步 ms，0 = 默认 50 */
    uint8_t        size;       /**< 色块长度（颗），0 = 默认 3，自动钳到 count */
} rgbled_chase_params_t;
#endif

#if RGBLED_ENABLE_EFFECT_THEATER
/** @brief 跑马灯参数（无状态，每 3 颗一组行进）。 */
typedef struct
{
    rgbled_color_t color1;     /**< 点亮组颜色 */
    rgbled_color_t color2;     /**< 熄灭组颜色 */
    uint16_t       step_ms;    /**< 每相位步 ms，0 = 默认 80 */
} rgbled_theater_params_t;
#endif

#if RGBLED_ENABLE_EFFECT_SCANNER
/** @brief 来回扫描 + 余晖参数（有状态）。work 须 >= count 字节。 */
typedef struct
{
    rgbled_color_t color;      /**< 扫描点颜色 */
    uint16_t       step_ms;    /**< 每颗移动 ms，0 = 默认 30 */
    uint8_t        decay;      /**< 余晖每步衰减量 0~255，0 = 默认 48 */
    uint8_t       *work;       /**< 调用方缓冲（>= count 字节），余晖强度 */
    /* ── 内部状态：调用方零初始化即可，勿手动修改 ── */
    uint16_t       pos;        /**< 当前扫描位置 */
    int8_t         dir;        /**< 当前方向 +1/-1 */
    uint32_t       acc_ms;     /**< 步进时间累积 */
    uint8_t        started;    /**< 首帧初始化标志 */
} rgbled_scanner_params_t;
#endif

#if RGBLED_ENABLE_EFFECT_COMET
/** @brief 彗星拖尾参数（有状态）。comets>1 即多彗星等距分布。work >= count。 */
typedef struct
{
    rgbled_color_t color;      /**< 彗星颜色 */
    uint16_t       step_ms;    /**< 每颗移动 ms，0 = 默认 30 */
    uint8_t        tail;       /**< 拖尾保留系数 0~255，0 = 默认 160 */
    uint8_t        comets;     /**< 彗星数量，0 = 1，自动钳到 count */
    uint8_t        dir;        /**< 0 = 正向，1 = 反向 */
    uint8_t       *work;       /**< 调用方缓冲（>= count 字节），拖尾强度 */
    /* ── 内部状态 ── */
    uint16_t       pos;
    uint32_t       acc_ms;
    uint8_t        started;
} rgbled_comet_params_t;
#endif

#if RGBLED_ENABLE_EFFECT_TWINKLE
/** @brief 固定色随机星闪参数（有状态）。work >= count。 */
typedef struct
{
    rgbled_color_t color;      /**< 星闪颜色 */
    uint16_t       step_ms;    /**< 每淡出/生成 tick ms，0 = 默认 30 */
    uint8_t        fade;       /**< 每 tick 衰减量，0 = 默认 32 */
    uint8_t        density;    /**< 生成概率 0~255，按灯数放大尝试次数；0 = 默认 64 */
    uint32_t       seed;       /**< PRNG 种子，0 = 首帧用 now_ms 自动播种 */
    uint8_t       *work;       /**< 调用方缓冲（>= count 字节），星闪强度 */
    /* ── 内部状态 ── */
    uint32_t       acc_ms;
    uint8_t        started;
} rgbled_twinkle_params_t;
#endif

#if RGBLED_ENABLE_EFFECT_TWINKLE_FADE
/** @brief 随机彩色星闪淡出参数（有状态）。每颗颜色由 index+seed 哈希得出，
 *         不依赖 HSV。work >= count。 */
typedef struct
{
    uint16_t       step_ms;    /**< 每 tick ms，0 = 默认 40 */
    uint8_t        fade;       /**< 每 tick 衰减量，0 = 默认 16 */
    uint8_t        density;    /**< 生成概率 0~255，按灯数放大尝试次数；0 = 默认 48 */
    uint32_t       seed;       /**< PRNG 种子，0 = 自动播种 */
    uint8_t       *work;       /**< 调用方缓冲（>= count 字节），星闪强度 */
    /* ── 内部状态 ── */
    uint32_t       acc_ms;
    uint8_t        started;
} rgbled_twinkle_fade_params_t;
#endif

#if RGBLED_ENABLE_EFFECT_BLINK
/** @brief 双色交替闪变参数（无状态）。 */
typedef struct
{
    rgbled_color_t color1;     /**< 前半周期颜色 */
    rgbled_color_t color2;     /**< 后半周期颜色 */
    uint16_t       period_ms;  /**< 完整周期 ms，0 = 默认 1000 */
} rgbled_blink_params_t;
#endif

#if RGBLED_ENABLE_EFFECT_STROBE
/** @brief 爆闪参数（无状态，短亮长灭）。 */
typedef struct
{
    rgbled_color_t color;      /**< 闪光颜色 */
    uint16_t       on_ms;      /**< 点亮时长 ms，0 = 默认 50 */
    uint16_t       off_ms;     /**< 熄灭时长 ms，0 = 默认 950 */
} rgbled_strobe_params_t;
#endif

#if RGBLED_ENABLE_EFFECT_RUNNING
/** @brief 正弦波浪运行灯参数（无状态）。 */
typedef struct
{
    rgbled_color_t color;      /**< 波浪颜色 */
    uint16_t       period_ms;  /**< 波浪行进周期 ms，0 = 默认 2000 */
    uint8_t        width;      /**< 整带正弦周期数，0 = 默认 1 */
} rgbled_running_params_t;
#endif

#if RGBLED_ENABLE_EFFECT_GRADIENT
/** @brief 双色渐变参数（无状态）。shift_ms=0 为静态渐变，>0 缓慢流动。 */
typedef struct
{
    rgbled_color_t color1;     /**< 起始颜色 */
    rgbled_color_t color2;     /**< 结束颜色 */
    uint16_t       shift_ms;   /**< 流动步进 ms，0 = 静态不流动 */
} rgbled_gradient_params_t;
#endif

#if RGBLED_ENABLE_EFFECT_FADE
/** @brief 双色交叉往返渐变参数（无状态）。 */
typedef struct
{
    rgbled_color_t color1;     /**< 颜色 A */
    rgbled_color_t color2;     /**< 颜色 B */
    uint16_t       period_ms;  /**< 完整往返周期 ms，0 = 默认 4000 */
} rgbled_fade_params_t;
#endif

#if RGBLED_ENABLE_EFFECT_FIRE
/** @brief 火焰模拟参数（有状态，整数热扩散 + 火花）。work >= count。 */
typedef struct
{
    uint16_t       step_ms;    /**< 每步 ms，0 = 默认 30 */
    uint8_t        cooling;    /**< 冷却强度，0 = 默认 80 */
    uint8_t        sparking;   /**< 火花概率 0~255，0 = 默认 120 */
    uint32_t       seed;       /**< PRNG 种子，0 = 自动播种 */
    uint8_t       *work;       /**< 调用方缓冲（>= count 字节），热度 */
    /* ── 内部状态 ── */
    uint32_t       acc_ms;
    uint8_t        started;
} rgbled_fire_params_t;
#endif

#if RGBLED_ENABLE_EFFECT_RAINBOW_CHASE && RGBLED_ENABLE_HSV
/** @brief 彩虹跑马参数（无状态，依赖 HSV）。 */
typedef struct
{
    uint16_t step_ms;          /**< 每相位步 ms，0 = 默认 50 */
} rgbled_rainbow_chase_params_t;
#endif

/* ══════════════════════════════════════════════════════════════════════════
 * 扩展特效声明（签名同 rgbled_effect_fn_t）
 * ══════════════════════════════════════════════════════════════════════════ */

#if RGBLED_ENABLE_EFFECT_BREATHE
/**
 * @brief   可调周期呼吸（参数化入口）。
 * @param   effect_ctx  NULL = 默认白色 2000ms；否则指向 rgbled_breathe_params_t。
 * @note    legacy 固定 2s 入口见 rgbled.h 的 rgbled_effect_breathe（接收色指针）。
 */
rgbled_result_t rgbled_effect_breathe_ex(rgbled_dev_t *dev, uint32_t now_ms,
                                         uint32_t elapsed_ms, void *effect_ctx);
#endif

#if RGBLED_ENABLE_EFFECT_WIPE
/** @brief 双色乒乓流水填充。ctx=NULL 用默认；否则 rgbled_wipe_params_t*。 */
rgbled_result_t rgbled_effect_wipe(rgbled_dev_t *dev, uint32_t now_ms,
                                   uint32_t elapsed_ms, void *effect_ctx);
#endif

#if RGBLED_ENABLE_EFFECT_CHASE
/** @brief 色块追逐。ctx=NULL 用默认；否则 rgbled_chase_params_t*。 */
rgbled_result_t rgbled_effect_chase(rgbled_dev_t *dev, uint32_t now_ms,
                                    uint32_t elapsed_ms, void *effect_ctx);
#endif

#if RGBLED_ENABLE_EFFECT_THEATER
/** @brief 跑马灯。ctx=NULL 用默认；否则 rgbled_theater_params_t*。 */
rgbled_result_t rgbled_effect_theater(rgbled_dev_t *dev, uint32_t now_ms,
                                      uint32_t elapsed_ms, void *effect_ctx);
#endif

#if RGBLED_ENABLE_EFFECT_SCANNER
/** @brief 来回扫描 + 余晖（有状态）。ctx 必须为 rgbled_scanner_params_t*（含 work）。 */
rgbled_result_t rgbled_effect_scanner(rgbled_dev_t *dev, uint32_t now_ms,
                                      uint32_t elapsed_ms, void *effect_ctx);
#endif

#if RGBLED_ENABLE_EFFECT_COMET
/** @brief 彗星拖尾（有状态）。ctx 必须为 rgbled_comet_params_t*（含 work）。 */
rgbled_result_t rgbled_effect_comet(rgbled_dev_t *dev, uint32_t now_ms,
                                    uint32_t elapsed_ms, void *effect_ctx);
#endif

#if RGBLED_ENABLE_EFFECT_TWINKLE
/** @brief 固定色随机星闪（有状态）。ctx 必须为 rgbled_twinkle_params_t*（含 work）。 */
rgbled_result_t rgbled_effect_twinkle(rgbled_dev_t *dev, uint32_t now_ms,
                                      uint32_t elapsed_ms, void *effect_ctx);
#endif

#if RGBLED_ENABLE_EFFECT_TWINKLE_FADE
/** @brief 随机彩色星闪淡出（有状态）。ctx 必须为 rgbled_twinkle_fade_params_t*。 */
rgbled_result_t rgbled_effect_twinkle_fade(rgbled_dev_t *dev, uint32_t now_ms,
                                           uint32_t elapsed_ms, void *effect_ctx);
#endif

#if RGBLED_ENABLE_EFFECT_BLINK
/** @brief 双色交替闪变。ctx=NULL 用默认；否则 rgbled_blink_params_t*。 */
rgbled_result_t rgbled_effect_blink(rgbled_dev_t *dev, uint32_t now_ms,
                                    uint32_t elapsed_ms, void *effect_ctx);
#endif

#if RGBLED_ENABLE_EFFECT_STROBE
/** @brief 爆闪。ctx=NULL 用默认；否则 rgbled_strobe_params_t*。 */
rgbled_result_t rgbled_effect_strobe(rgbled_dev_t *dev, uint32_t now_ms,
                                     uint32_t elapsed_ms, void *effect_ctx);
#endif

#if RGBLED_ENABLE_EFFECT_RUNNING
/** @brief 正弦波浪运行灯。ctx=NULL 用默认；否则 rgbled_running_params_t*。 */
rgbled_result_t rgbled_effect_running(rgbled_dev_t *dev, uint32_t now_ms,
                                      uint32_t elapsed_ms, void *effect_ctx);
#endif

#if RGBLED_ENABLE_EFFECT_GRADIENT
/** @brief 双色渐变。ctx=NULL 用默认；否则 rgbled_gradient_params_t*。 */
rgbled_result_t rgbled_effect_gradient(rgbled_dev_t *dev, uint32_t now_ms,
                                       uint32_t elapsed_ms, void *effect_ctx);
#endif

#if RGBLED_ENABLE_EFFECT_FADE
/** @brief 双色交叉往返渐变。ctx=NULL 用默认；否则 rgbled_fade_params_t*。 */
rgbled_result_t rgbled_effect_fade(rgbled_dev_t *dev, uint32_t now_ms,
                                   uint32_t elapsed_ms, void *effect_ctx);
#endif

#if RGBLED_ENABLE_EFFECT_FIRE
/** @brief 火焰模拟（有状态）。ctx 必须为 rgbled_fire_params_t*（含 work）。 */
rgbled_result_t rgbled_effect_fire(rgbled_dev_t *dev, uint32_t now_ms,
                                   uint32_t elapsed_ms, void *effect_ctx);
#endif

#if RGBLED_ENABLE_EFFECT_RAINBOW_CHASE && RGBLED_ENABLE_HSV
/** @brief 彩虹跑马。ctx=NULL 用默认；否则 rgbled_rainbow_chase_params_t*。 */
rgbled_result_t rgbled_effect_rainbow_chase(rgbled_dev_t *dev, uint32_t now_ms,
                                            uint32_t elapsed_ms, void *effect_ctx);
#endif

/* ══════════════════════════════════════════════════════════════════════════
 * 特效 ID 注册表访问
 * ══════════════════════════════════════════════════════════════════════════ */

/**
 * @brief   按固定 ID 查找已编译特效的回调函数。
 * @param   id  特效 ID（rgbled_effect_id_t）。
 * @return  对应特效函数指针；ID 被裁剪或非法时返回 NULL。
 * @note    BREATHE 返回可调周期入口 rgbled_effect_breathe_ex；
 *          STATIC 返回 rgbled_effect_static（ctx 须为色指针）。
 */
rgbled_effect_fn_t rgbled_effect_find(rgbled_effect_id_t id);

/**
 * @brief   按固定 ID 注册并启动特效（本地切换便捷入口）。
 * @details 内部经注册表查找回调后调用 rgbled_set_effect()。ctx 语义随
 *          目标特效而定：STATIC 为 rgbled_color_t*；BREATHE 为
 *          rgbled_breathe_params_t*（或 NULL）；其余见各特效声明。
 * @param   dev  已初始化的设备句柄。
 * @param   id   特效 ID。
 * @param   ctx  传给特效的上下文，由调用方管理。
 * @retval  RGBLED_OK              注册成功。
 * @retval  RGBLED_ERR_PARAM       dev 为 NULL。
 * @retval  RGBLED_ERR_NOT_READY   实例未初始化。
 * @retval  RGBLED_ERR_NOT_SUPPORTED  ID 被裁剪或非法。
 */
rgbled_result_t rgbled_set_effect_id(rgbled_dev_t *dev, rgbled_effect_id_t id,
                                     void *ctx);

#ifdef __cplusplus
}
#endif

#endif /* RGBLED_EFFECTS_H */