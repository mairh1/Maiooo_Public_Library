/**
 * @file    rgbled_effects.c
 * @brief   RGB 灯库内置特效实现（17 个）与特效 ID 注册表
 * @details 特效只改写像素缓冲，不触发发送；应用每帧调用 rgbled_update()
 *          后需自行调用 rgbled_show()。
 *
 *          实现约定：
 *          - 无状态特效由 now_ms 取模驱动，支持计时器回绕；ctx=NULL 用默认参数。
 *          - 有状态特效（scanner/comet/twinkle/twinkle_fade/fire）由 elapsed_ms
 *            累积步进（帧率无关），状态与 work 缓冲均在调用方 ctx 内，库零静态
 *            可变状态；首帧自动清零 work 并播种，每帧步进次数封顶以防长时间
 *            暂停后的追帧风暴。
 *          - 随机数用内置 xorshift32，不依赖 rand()/stdlib；无浮点、无 malloc。
 *
 * @note    仅在 RGBLED_ENABLE_EFFECTS=1 时参与编译；各特效再受对应裁剪宏约束。
 * @author  Maiooo
 * @version 1.2.0
 * @date    2026-11-27
 */

#include "rgbled.h"

#include <string.h>

#if RGBLED_ENABLE_EFFECTS

/* ══════════════════════════════════════════════════════════════════════════
 * 私有工具函数
 * ══════════════════════════════════════════════════════════════════════════ */

#if RGBLED_ENABLE_EFFECT_BREATHE || RGBLED_ENABLE_EFFECT_FADE
/**
 * @brief   通用三角波亮度系数（0~255）。
 * @details 周期 period_ms，前半周期线性升到 255，后半线性回落到 0；
 *          相位取自 now_ms 对 period 取模，回绕安全。period_ms=2000 时
 *          与 legacy 呼吸波形逐位一致。
 * @param   now_ms     当前时基（毫秒）。
 * @param   period_ms  周期（毫秒），0 会被钳为 1 以防除零。
 * @return  亮度系数 0~255。
 */
static uint8_t rgbled_triangle(uint32_t now_ms, uint16_t period_ms)
{
    uint32_t period = (period_ms == 0U) ? 1U : (uint32_t)period_ms;
    uint32_t half = period / 2U;
    uint32_t phase = now_ms % period;
    if (half == 0U)
    {
        half = 1U;
    }
    if (phase < half)
    {
        return (uint8_t)((phase * 255U) / half);
    }
    return (uint8_t)(((period - phase) * 255U) / half);
}
#endif

#if RGBLED_ENABLE_EFFECT_TWINKLE || RGBLED_ENABLE_EFFECT_TWINKLE_FADE || \
    RGBLED_ENABLE_EFFECT_FIRE
/**
 * @brief   xorshift32 伪随机数发生器（就地更新状态）。
 * @param   state  非零 PRNG 状态指针。
 * @return  下一个 32 位伪随机数。
 */
static uint32_t rgbled_xorshift32(uint32_t *state)
{
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

/**
 * @brief   首帧播种：seed 为 0 时用 now_ms 生成非零种子。
 * @param   seed    种子指针（就地更新）。
 * @param   now_ms  当前时基。
 */
static void rgbled_seed_init(uint32_t *seed, uint32_t now_ms)
{
    if (*seed == 0U)
    {
        *seed = (now_ms | 1U);
    }
}
#endif

#if RGBLED_ENABLE_EFFECT_TWINKLE || RGBLED_ENABLE_EFFECT_TWINKLE_FADE
/**
 * @brief   计算单个 tick 内的星点生成尝试次数。
 * @details density 是单次尝试的概率；固定每 tick 只试一次会让长灯带的
 *          星点过稀，按 count*density/4096 增加尝试次数，短灯带仍为 1 次。
 * @param   count    灯珠数量。
 * @param   density  单次尝试概率 0~255。
 * @return  尝试次数，1~16。
 */
static uint8_t rgbled_twinkle_tries(uint16_t count, uint8_t density)
{
    uint32_t tries = 1U + (((uint32_t)count * density) >> 12U);
    return (tries > 16U) ? 16U : (uint8_t)tries;
}
#endif

#if RGBLED_ENABLE_EFFECT_FIRE
/** @brief 饱和加法（uint8_t），用于火花加热。 */
static uint8_t rgbled_sat_add(uint8_t a, uint8_t b)
{
    uint16_t sum = (uint16_t)a + (uint16_t)b;
    return (sum > 255U) ? 255U : (uint8_t)sum;
}

/**
 * @brief   火焰热度调色板：黑 → 红 → 黄 → 白（纯整数）。
 * @param   heat  热度 0~255。
 * @return  对应 RGB 颜色。
 */
static rgbled_color_t rgbled_fire_palette(uint8_t heat)
{
    uint8_t t192 = (uint8_t)(((uint16_t)heat * 191U) / 255U);
    uint8_t ramp = (uint8_t)((t192 & 0x3FU) << 2);   /* 0..252 */
    if ((t192 & 0x80U) != 0U)
    {
        return rgbled_color(255U, 255U, ramp);        /* 白热区 */
    }
    if ((t192 & 0x40U) != 0U)
    {
        return rgbled_color(255U, ramp, 0U);          /* 黄区 */
    }
    return rgbled_color(ramp, 0U, 0U);                /* 红区 */
}
#endif

#if RGBLED_ENABLE_EFFECT_TWINKLE_FADE
/**
 * @brief   由灯珠索引生成稳定的伪随机颜色（不依赖 HSV）。
 * @details 用整数散列把 index 映射到 RGB，同一索引颜色固定，整体呈随机彩色。
 * @param   index  灯珠索引。
 * @return  伪随机颜色。
 */
static rgbled_color_t rgbled_twinkle_fade_color(uint16_t index)
{
    uint32_t h = ((uint32_t)index * 2654435761U) ^ 0x9E3779B9U;
    h ^= h >> 16;
    h *= 0x7FEB352DU;
    h ^= h >> 15;
    return rgbled_color((uint8_t)(h & 0xFFU),
                        (uint8_t)((h >> 8) & 0xFFU),
                        (uint8_t)((h >> 16) & 0xFFU));
}
#endif

#if RGBLED_ENABLE_EFFECT_RUNNING
/** @brief 64 点正弦表（一个完整周期，0~255），仅占 flash。 */
static const uint8_t rgbled_sine_table[64] = {
    128U, 140U, 153U, 165U, 177U, 188U, 199U, 209U,
    218U, 226U, 234U, 240U, 245U, 250U, 253U, 254U,
    255U, 254U, 253U, 250U, 245U, 240U, 234U, 226U,
    218U, 209U, 199U, 188U, 177U, 165U, 153U, 140U,
    128U, 115U, 103U, 91U,  79U,  68U,  57U,  47U,
    38U,  30U,  22U,  16U,  10U,  6U,   3U,   2U,
    1U,   2U,   3U,   6U,   10U,  16U,  22U,  30U,
    38U,  47U,  57U,  68U,  79U,  91U,  103U, 115U
};
#endif

/* ══════════════════════════════════════════════════════════════════════════
 * 原有参考特效（保持向后兼容）
 * ══════════════════════════════════════════════════════════════════════════ */

#if RGBLED_ENABLE_EFFECT_STATIC
rgbled_result_t rgbled_effect_static(rgbled_dev_t *dev, uint32_t now_ms,
                                     uint32_t elapsed_ms, void *effect_ctx)
{
    const rgbled_color_t *color = (const rgbled_color_t *)effect_ctx;
    (void)now_ms;
    (void)elapsed_ms;
    if (color == NULL)
    {
        return RGBLED_ERR_PARAM;
    }
    return rgbled_fill(dev, *color);
}
#endif

#if RGBLED_ENABLE_EFFECT_BREATHE
/* legacy 入口：ctx 指向 rgbled_color_t（必选），固定 2000ms 三角波。
 * 行为与 1.1.0 逐位一致；可调周期请用 rgbled_effect_breathe_ex。 */
rgbled_result_t rgbled_effect_breathe(rgbled_dev_t *dev, uint32_t now_ms,
                                      uint32_t elapsed_ms, void *effect_ctx)
{
    const rgbled_color_t *color = (const rgbled_color_t *)effect_ctx;
    (void)elapsed_ms;
    if (color == NULL)
    {
        return RGBLED_ERR_PARAM;
    }
    return rgbled_fill(dev, rgbled_color_scale(*color,
                                               rgbled_triangle(now_ms, 2000U)));
}

/* 参数化入口：ctx=NULL 默认白色 2000ms；否则 rgbled_breathe_params_t*。 */
rgbled_result_t rgbled_effect_breathe_ex(rgbled_dev_t *dev, uint32_t now_ms,
                                         uint32_t elapsed_ms, void *effect_ctx)
{
    rgbled_breathe_params_t def;
    const rgbled_breathe_params_t *p;
    uint16_t period;
    (void)elapsed_ms;
    if (dev == NULL)
    {
        return RGBLED_ERR_PARAM;
    }
    if (effect_ctx == NULL)
    {
        def.color = rgbled_color(255U, 255U, 255U);
        def.period_ms = 0U;
        p = &def;
    }
    else
    {
        p = (const rgbled_breathe_params_t *)effect_ctx;
    }
    period = (p->period_ms == 0U) ? 2000U : p->period_ms;
    return rgbled_fill(dev, rgbled_color_scale(p->color,
                                               rgbled_triangle(now_ms, period)));
}
#endif

#if RGBLED_ENABLE_EFFECT_RAINBOW && RGBLED_ENABLE_HSV
/* 流动彩虹：ctx=NULL 等价 step_ms=20（与 legacy 一致）；否则 rgbled_rainbow_params_t*。 */
rgbled_result_t rgbled_effect_rainbow(rgbled_dev_t *dev, uint32_t now_ms,
                                      uint32_t elapsed_ms, void *effect_ctx)
{
    const rgbled_rainbow_params_t *p =
        (const rgbled_rainbow_params_t *)effect_ctx;
    uint16_t step = ((p != NULL) && (p->step_ms != 0U)) ? p->step_ms : 20U;
    uint8_t offset = (uint8_t)((now_ms / step) & 0xFFU);
    uint16_t index;
    (void)elapsed_ms;
    if (dev == NULL)
    {
        return RGBLED_ERR_PARAM;
    }
    for (index = 0U; index < dev->count; ++index)
    {
        rgbled_hsv_t hsv;
        hsv.h = (uint8_t)(offset + (uint8_t)((index * 256U) / dev->count));
        hsv.s = 255U;
        hsv.v = 255U;
        dev->pixels[index] = rgbled_color_from_hsv(hsv);
    }
    return RGBLED_OK;
}
#endif

/* ══════════════════════════════════════════════════════════════════════════
 * 新增无状态特效
 * ══════════════════════════════════════════════════════════════════════════ */

#if RGBLED_ENABLE_EFFECT_WIPE
rgbled_result_t rgbled_effect_wipe(rgbled_dev_t *dev, uint32_t now_ms,
                                   uint32_t elapsed_ms, void *effect_ctx)
{
    rgbled_wipe_params_t def;
    const rgbled_wipe_params_t *p;
    uint16_t step;
    uint32_t total;
    uint32_t phase;
    uint16_t i;
    (void)elapsed_ms;
    if (dev == NULL)
    {
        return RGBLED_ERR_PARAM;
    }
    if (effect_ctx == NULL)
    {
        def.color1 = rgbled_color(255U, 0U, 0U);
        def.color2 = rgbled_color(0U, 0U, 255U);
        def.step_ms = 0U;
        p = &def;
    }
    else
    {
        p = (const rgbled_wipe_params_t *)effect_ctx;
    }
    step = (p->step_ms == 0U) ? 30U : p->step_ms;
    total = (uint32_t)dev->count * 2U;
    phase = (now_ms / step) % total;
    for (i = 0U; i < dev->count; ++i)
    {
        if (phase < (uint32_t)dev->count)
        {
            dev->pixels[i] = ((uint32_t)i < phase) ? p->color1 : p->color2;
        }
        else
        {
            uint32_t k = phase - (uint32_t)dev->count;
            dev->pixels[i] = ((uint32_t)i < k) ? p->color2 : p->color1;
        }
    }
    return RGBLED_OK;
}
#endif

#if RGBLED_ENABLE_EFFECT_CHASE
rgbled_result_t rgbled_effect_chase(rgbled_dev_t *dev, uint32_t now_ms,
                                    uint32_t elapsed_ms, void *effect_ctx)
{
    rgbled_chase_params_t def;
    const rgbled_chase_params_t *p;
    uint16_t step;
    uint16_t size;
    uint16_t pos;
    uint16_t i;
    (void)elapsed_ms;
    if (dev == NULL)
    {
        return RGBLED_ERR_PARAM;
    }
    if (effect_ctx == NULL)
    {
        def.color1 = rgbled_color(255U, 0U, 0U);
        def.color2 = rgbled_color(0U, 0U, 0U);
        def.step_ms = 0U;
        def.size = 0U;
        p = &def;
    }
    else
    {
        p = (const rgbled_chase_params_t *)effect_ctx;
    }
    step = (p->step_ms == 0U) ? 50U : p->step_ms;
    size = (p->size == 0U) ? 3U : (uint16_t)p->size;
    if (size > dev->count)
    {
        size = dev->count;
    }
    pos = (uint16_t)((now_ms / step) % dev->count);
    for (i = 0U; i < dev->count; ++i)
    {
        uint16_t dist = (uint16_t)((i + dev->count - pos) % dev->count);
        dev->pixels[i] = (dist < size) ? p->color1 : p->color2;
    }
    return RGBLED_OK;
}
#endif

#if RGBLED_ENABLE_EFFECT_THEATER
rgbled_result_t rgbled_effect_theater(rgbled_dev_t *dev, uint32_t now_ms,
                                      uint32_t elapsed_ms, void *effect_ctx)
{
    rgbled_theater_params_t def;
    const rgbled_theater_params_t *p;
    uint16_t step;
    uint16_t phase;
    uint16_t i;
    (void)elapsed_ms;
    if (dev == NULL)
    {
        return RGBLED_ERR_PARAM;
    }
    if (effect_ctx == NULL)
    {
        def.color1 = rgbled_color(255U, 0U, 0U);
        def.color2 = rgbled_color(0U, 0U, 0U);
        def.step_ms = 0U;
        p = &def;
    }
    else
    {
        p = (const rgbled_theater_params_t *)effect_ctx;
    }
    step = (p->step_ms == 0U) ? 80U : p->step_ms;
    phase = (uint16_t)((now_ms / step) % 3U);
    for (i = 0U; i < dev->count; ++i)
    {
        dev->pixels[i] = (((i + phase) % 3U) == 0U) ? p->color1 : p->color2;
    }
    return RGBLED_OK;
}
#endif

#if RGBLED_ENABLE_EFFECT_BLINK
rgbled_result_t rgbled_effect_blink(rgbled_dev_t *dev, uint32_t now_ms,
                                    uint32_t elapsed_ms, void *effect_ctx)
{
    rgbled_blink_params_t def;
    const rgbled_blink_params_t *p;
    uint16_t period;
    uint16_t half;
    uint32_t phase;
    (void)elapsed_ms;
    if (dev == NULL)
    {
        return RGBLED_ERR_PARAM;
    }
    if (effect_ctx == NULL)
    {
        def.color1 = rgbled_color(255U, 0U, 0U);
        def.color2 = rgbled_color(0U, 0U, 255U);
        def.period_ms = 0U;
        p = &def;
    }
    else
    {
        p = (const rgbled_blink_params_t *)effect_ctx;
    }
    period = (p->period_ms == 0U) ? 1000U : p->period_ms;
    half = (uint16_t)(period / 2U);
    if (half == 0U)
    {
        half = 1U;
    }
    phase = now_ms % period;
    return rgbled_fill(dev, (phase < half) ? p->color1 : p->color2);
}
#endif

#if RGBLED_ENABLE_EFFECT_STROBE
rgbled_result_t rgbled_effect_strobe(rgbled_dev_t *dev, uint32_t now_ms,
                                     uint32_t elapsed_ms, void *effect_ctx)
{
    rgbled_strobe_params_t def;
    const rgbled_strobe_params_t *p;
    uint16_t on;
    uint16_t off;
    uint32_t cycle;
    uint32_t phase;
    (void)elapsed_ms;
    if (dev == NULL)
    {
        return RGBLED_ERR_PARAM;
    }
    if (effect_ctx == NULL)
    {
        def.color = rgbled_color(255U, 255U, 255U);
        def.on_ms = 0U;
        def.off_ms = 0U;
        p = &def;
    }
    else
    {
        p = (const rgbled_strobe_params_t *)effect_ctx;
    }
    on = (p->on_ms == 0U) ? 50U : p->on_ms;
    off = (p->off_ms == 0U) ? 950U : p->off_ms;
    cycle = (uint32_t)on + (uint32_t)off;
    if (cycle == 0U)
    {
        cycle = 1U;
    }
    phase = now_ms % cycle;
    return rgbled_fill(dev, (phase < on) ? p->color
                                         : rgbled_color(0U, 0U, 0U));
}
#endif

#if RGBLED_ENABLE_EFFECT_RUNNING
rgbled_result_t rgbled_effect_running(rgbled_dev_t *dev, uint32_t now_ms,
                                      uint32_t elapsed_ms, void *effect_ctx)
{
    rgbled_running_params_t def;
    const rgbled_running_params_t *p;
    uint16_t period;
    uint16_t width;
    uint8_t wave;
    uint16_t i;
    (void)elapsed_ms;
    if (dev == NULL)
    {
        return RGBLED_ERR_PARAM;
    }
    if (effect_ctx == NULL)
    {
        def.color = rgbled_color(0U, 0U, 255U);
        def.period_ms = 0U;
        def.width = 0U;
        p = &def;
    }
    else
    {
        p = (const rgbled_running_params_t *)effect_ctx;
    }
    period = (p->period_ms == 0U) ? 2000U : p->period_ms;
    width = (p->width == 0U) ? 1U : (uint16_t)p->width;
    wave = (uint8_t)(((now_ms % period) * 64U) / period);
    for (i = 0U; i < dev->count; ++i)
    {
        uint8_t idx = (uint8_t)((((uint32_t)i * width * 64U) / dev->count +
                                 wave) & 63U);
        dev->pixels[i] = rgbled_color_scale(p->color, rgbled_sine_table[idx]);
    }
    return RGBLED_OK;
}
#endif

#if RGBLED_ENABLE_EFFECT_GRADIENT
rgbled_result_t rgbled_effect_gradient(rgbled_dev_t *dev, uint32_t now_ms,
                                       uint32_t elapsed_ms, void *effect_ctx)
{
    rgbled_gradient_params_t def;
    const rgbled_gradient_params_t *p;
    uint16_t denom;
    uint16_t i;
    (void)elapsed_ms;
    if (dev == NULL)
    {
        return RGBLED_ERR_PARAM;
    }
    if (effect_ctx == NULL)
    {
        def.color1 = rgbled_color(255U, 0U, 0U);
        def.color2 = rgbled_color(0U, 0U, 255U);
        def.shift_ms = 0U;
        p = &def;
    }
    else
    {
        p = (const rgbled_gradient_params_t *)effect_ctx;
    }
    denom = (dev->count > 1U) ? (uint16_t)(dev->count - 1U) : 1U;
    for (i = 0U; i < dev->count; ++i)
    {
        uint8_t base = (uint8_t)(((uint32_t)i * 255U) / denom);
        uint8_t amount = base;
        if (p->shift_ms != 0U)
        {
            uint16_t pos = (uint16_t)((uint16_t)base +
                                      (uint16_t)((now_ms / p->shift_ms) & 0xFFU));
            if (pos > 255U)
            {
                pos = (uint16_t)(510U - pos);   /* 256~509 折返，避免硬跳变 */
            }
            amount = (uint8_t)pos;
        }
        dev->pixels[i] = rgbled_color_mix(p->color1, p->color2, amount);
    }
    return RGBLED_OK;
}
#endif

#if RGBLED_ENABLE_EFFECT_FADE
rgbled_result_t rgbled_effect_fade(rgbled_dev_t *dev, uint32_t now_ms,
                                   uint32_t elapsed_ms, void *effect_ctx)
{
    rgbled_fade_params_t def;
    const rgbled_fade_params_t *p;
    uint16_t period;
    uint8_t amount;
    (void)elapsed_ms;
    if (dev == NULL)
    {
        return RGBLED_ERR_PARAM;
    }
    if (effect_ctx == NULL)
    {
        def.color1 = rgbled_color(255U, 0U, 0U);
        def.color2 = rgbled_color(0U, 0U, 255U);
        def.period_ms = 0U;
        p = &def;
    }
    else
    {
        p = (const rgbled_fade_params_t *)effect_ctx;
    }
    period = (p->period_ms == 0U) ? 4000U : p->period_ms;
    amount = rgbled_triangle(now_ms, period);
    return rgbled_fill(dev, rgbled_color_mix(p->color1, p->color2, amount));
}
#endif

#if RGBLED_ENABLE_EFFECT_RAINBOW_CHASE && RGBLED_ENABLE_HSV
rgbled_result_t rgbled_effect_rainbow_chase(rgbled_dev_t *dev, uint32_t now_ms,
                                            uint32_t elapsed_ms, void *effect_ctx)
{
    const rgbled_rainbow_chase_params_t *p =
        (const rgbled_rainbow_chase_params_t *)effect_ctx;
    uint16_t step = ((p != NULL) && (p->step_ms != 0U)) ? p->step_ms : 50U;
    uint16_t phase = (uint16_t)((now_ms / step) % 3U);
    uint16_t i;
    (void)elapsed_ms;
    if (dev == NULL)
    {
        return RGBLED_ERR_PARAM;
    }
    for (i = 0U; i < dev->count; ++i)
    {
        if (((i + phase) % 3U) == 0U)
        {
            rgbled_hsv_t hsv;
            hsv.h = (uint8_t)((uint8_t)((i * 256U) / dev->count) +
                              (uint8_t)(now_ms / step));
            hsv.s = 255U;
            hsv.v = 255U;
            dev->pixels[i] = rgbled_color_from_hsv(hsv);
        }
        else
        {
            dev->pixels[i] = rgbled_color(0U, 0U, 0U);
        }
    }
    return RGBLED_OK;
}
#endif

/* ══════════════════════════════════════════════════════════════════════════
 * 新增有状态特效（状态与 work 缓冲均在调用方 ctx 内）
 * ══════════════════════════════════════════════════════════════════════════ */

#if RGBLED_ENABLE_EFFECT_SCANNER
rgbled_result_t rgbled_effect_scanner(rgbled_dev_t *dev, uint32_t now_ms,
                                      uint32_t elapsed_ms, void *effect_ctx)
{
    rgbled_scanner_params_t *p = (rgbled_scanner_params_t *)effect_ctx;
    uint16_t step;
    uint8_t decay;
    uint16_t i;
    uint8_t steps;
    if ((dev == NULL) || (p == NULL) || (p->work == NULL))
    {
        return RGBLED_ERR_PARAM;
    }
    step = (p->step_ms == 0U) ? 30U : p->step_ms;
    decay = (p->decay == 0U) ? 48U : p->decay;
    if (p->started == 0U)
    {
        memset(p->work, 0, dev->count);
        p->pos = 0U;
        p->dir = 1;
        p->acc_ms = 0U;
        p->work[0] = 255U;
        p->started = 1U;
    }
    p->acc_ms += elapsed_ms;
    steps = 0U;
    while ((p->acc_ms >= step) && (steps < 8U))
    {
        for (i = 0U; i < dev->count; ++i)
        {
            p->work[i] = (p->work[i] > decay) ? (uint8_t)(p->work[i] - decay) : 0U;
        }
        if (dev->count == 1U)
        {
            p->pos = 0U;
        }
        else
        {
            int16_t next = (int16_t)((int16_t)p->pos + p->dir);
            if (next <= 0)
            {
                next = 0;
                p->dir = 1;
            }
            else if (next >= (int16_t)(dev->count - 1U))
            {
                next = (int16_t)(dev->count - 1U);
                p->dir = -1;
            }
            p->pos = (uint16_t)next;
        }
        p->work[p->pos] = 255U;
        p->acc_ms -= step;
        ++steps;
    }
    if (p->acc_ms >= step)
    {
        p->acc_ms = 0U;
    }
    for (i = 0U; i < dev->count; ++i)
    {
        dev->pixels[i] = rgbled_color_scale(p->color, p->work[i]);
    }
    (void)now_ms;
    return RGBLED_OK;
}
#endif

#if RGBLED_ENABLE_EFFECT_COMET
rgbled_result_t rgbled_effect_comet(rgbled_dev_t *dev, uint32_t now_ms,
                                    uint32_t elapsed_ms, void *effect_ctx)
{
    rgbled_comet_params_t *p = (rgbled_comet_params_t *)effect_ctx;
    uint16_t step;
    uint8_t tail;
    uint16_t n;
    uint16_t i;
    uint8_t steps;
    if ((dev == NULL) || (p == NULL) || (p->work == NULL))
    {
        return RGBLED_ERR_PARAM;
    }
    step = (p->step_ms == 0U) ? 30U : p->step_ms;
    tail = (p->tail == 0U) ? 160U : p->tail;
    n = (p->comets == 0U) ? 1U : (uint16_t)p->comets;
    if (n > dev->count)
    {
        n = dev->count;
    }
    if (p->started == 0U)
    {
        memset(p->work, 0, dev->count);
        p->pos = 0U;
        p->acc_ms = 0U;
        p->work[0] = 255U;
        p->started = 1U;
    }
    p->acc_ms += elapsed_ms;
    steps = 0U;
    while ((p->acc_ms >= step) && (steps < 8U))
    {
        uint16_t k;
        for (i = 0U; i < dev->count; ++i)
        {
            p->work[i] = (uint8_t)(((uint16_t)p->work[i] * tail) >> 8);
        }
        if (p->dir == 0U)
        {
            p->pos = (uint16_t)((p->pos + 1U) % dev->count);
        }
        else
        {
            p->pos = (uint16_t)((p->pos + dev->count - 1U) % dev->count);
        }
        for (k = 0U; k < n; ++k)
        {
            uint16_t head = (uint16_t)((p->pos + (uint32_t)k * dev->count / n) %
                                       dev->count);
            p->work[head] = 255U;
        }
        p->acc_ms -= step;
        ++steps;
    }
    if (p->acc_ms >= step)
    {
        p->acc_ms = 0U;
    }
    for (i = 0U; i < dev->count; ++i)
    {
        dev->pixels[i] = rgbled_color_scale(p->color, p->work[i]);
    }
    (void)now_ms;
    return RGBLED_OK;
}
#endif

#if RGBLED_ENABLE_EFFECT_TWINKLE
rgbled_result_t rgbled_effect_twinkle(rgbled_dev_t *dev, uint32_t now_ms,
                                      uint32_t elapsed_ms, void *effect_ctx)
{
    rgbled_twinkle_params_t *p = (rgbled_twinkle_params_t *)effect_ctx;
    uint16_t step;
    uint8_t fade;
    uint8_t density;
    uint16_t i;
    uint8_t steps;
    uint8_t tries;
    uint8_t t;
    if ((dev == NULL) || (p == NULL) || (p->work == NULL))
    {
        return RGBLED_ERR_PARAM;
    }
    step = (p->step_ms == 0U) ? 30U : p->step_ms;
    fade = (p->fade == 0U) ? 32U : p->fade;
    density = (p->density == 0U) ? 64U : p->density;
    tries = rgbled_twinkle_tries(dev->count, density);
    if (p->started == 0U)
    {
        memset(p->work, 0, dev->count);
        p->acc_ms = 0U;
        rgbled_seed_init(&p->seed, now_ms);
        p->started = 1U;
    }
    p->acc_ms += elapsed_ms;
    steps = 0U;
    while ((p->acc_ms >= step) && (steps < 8U))
    {
        for (i = 0U; i < dev->count; ++i)
        {
            p->work[i] = (p->work[i] > fade) ? (uint8_t)(p->work[i] - fade) : 0U;
        }
        for (t = 0U; t < tries; ++t)
        {
            if ((uint8_t)(rgbled_xorshift32(&p->seed) & 0xFFU) < density)
            {
                uint16_t idx =
                    (uint16_t)(rgbled_xorshift32(&p->seed) % dev->count);
                p->work[idx] = 255U;
            }
        }
        p->acc_ms -= step;
        ++steps;
    }
    if (p->acc_ms >= step)
    {
        p->acc_ms = 0U;
    }
    for (i = 0U; i < dev->count; ++i)
    {
        dev->pixels[i] = rgbled_color_scale(p->color, p->work[i]);
    }
    return RGBLED_OK;
}
#endif

#if RGBLED_ENABLE_EFFECT_TWINKLE_FADE
rgbled_result_t rgbled_effect_twinkle_fade(rgbled_dev_t *dev, uint32_t now_ms,
                                           uint32_t elapsed_ms, void *effect_ctx)
{
    rgbled_twinkle_fade_params_t *p = (rgbled_twinkle_fade_params_t *)effect_ctx;
    uint16_t step;
    uint8_t fade;
    uint8_t density;
    uint16_t i;
    uint8_t steps;
    uint8_t tries;
    uint8_t t;
    if ((dev == NULL) || (p == NULL) || (p->work == NULL))
    {
        return RGBLED_ERR_PARAM;
    }
    step = (p->step_ms == 0U) ? 40U : p->step_ms;
    fade = (p->fade == 0U) ? 16U : p->fade;
    density = (p->density == 0U) ? 48U : p->density;
    tries = rgbled_twinkle_tries(dev->count, density);
    if (p->started == 0U)
    {
        memset(p->work, 0, dev->count);
        p->acc_ms = 0U;
        rgbled_seed_init(&p->seed, now_ms);
        p->started = 1U;
    }
    p->acc_ms += elapsed_ms;
    steps = 0U;
    while ((p->acc_ms >= step) && (steps < 8U))
    {
        for (i = 0U; i < dev->count; ++i)
        {
            p->work[i] = (p->work[i] > fade) ? (uint8_t)(p->work[i] - fade) : 0U;
        }
        for (t = 0U; t < tries; ++t)
        {
            if ((uint8_t)(rgbled_xorshift32(&p->seed) & 0xFFU) < density)
            {
                uint16_t idx =
                    (uint16_t)(rgbled_xorshift32(&p->seed) % dev->count);
                p->work[idx] = 255U;
            }
        }
        p->acc_ms -= step;
        ++steps;
    }
    if (p->acc_ms >= step)
    {
        p->acc_ms = 0U;
    }
    for (i = 0U; i < dev->count; ++i)
    {
        dev->pixels[i] = rgbled_color_scale(rgbled_twinkle_fade_color(i),
                                            p->work[i]);
    }
    return RGBLED_OK;
}
#endif

#if RGBLED_ENABLE_EFFECT_FIRE
rgbled_result_t rgbled_effect_fire(rgbled_dev_t *dev, uint32_t now_ms,
                                   uint32_t elapsed_ms, void *effect_ctx)
{
    rgbled_fire_params_t *p = (rgbled_fire_params_t *)effect_ctx;
    uint16_t step;
    uint8_t cooling;
    uint8_t sparking;
    uint16_t coolmax;
    uint16_t i;
    uint8_t steps;
    if ((dev == NULL) || (p == NULL) || (p->work == NULL))
    {
        return RGBLED_ERR_PARAM;
    }
    step = (p->step_ms == 0U) ? 30U : p->step_ms;
    cooling = (p->cooling == 0U) ? 80U : p->cooling;
    sparking = (p->sparking == 0U) ? 120U : p->sparking;
    coolmax = (uint16_t)(((uint32_t)cooling * 10U) / dev->count + 2U);
    if (coolmax > 256U)
    {
        coolmax = 256U;    /* 取模上界钳到 256，避免结果被 uint8_t 截断 */
    }
    if (p->started == 0U)
    {
        memset(p->work, 0, dev->count);
        p->acc_ms = 0U;
        rgbled_seed_init(&p->seed, now_ms);
        p->started = 1U;
    }
    p->acc_ms += elapsed_ms;
    steps = 0U;
    while ((p->acc_ms >= step) && (steps < 8U))
    {
        /* 1) 冷却 */
        for (i = 0U; i < dev->count; ++i)
        {
            uint8_t cool = (uint8_t)(rgbled_xorshift32(&p->seed) % coolmax);
            p->work[i] = (p->work[i] > cool) ? (uint8_t)(p->work[i] - cool) : 0U;
        }
        /* 2) 热扩散向上（index 0 为底部） */
        if (dev->count >= 3U)
        {
            for (i = (uint16_t)(dev->count - 1U); i >= 2U; --i)
            {
                p->work[i] = (uint8_t)(((uint16_t)p->work[i - 1U] +
                                        p->work[i - 2U] +
                                        p->work[i - 2U]) / 3U);
            }
        }
        /* 3) 底部火花 */
        if ((uint8_t)(rgbled_xorshift32(&p->seed) & 0xFFU) < sparking)
        {
            uint16_t span = (dev->count < 3U) ? dev->count : 3U;
            uint16_t y = (uint16_t)(rgbled_xorshift32(&p->seed) % span);
            uint8_t boost = (uint8_t)(160U + rgbled_xorshift32(&p->seed) % 96U);
            p->work[y] = rgbled_sat_add(p->work[y], boost);
        }
        p->acc_ms -= step;
        ++steps;
    }
    if (p->acc_ms >= step)
    {
        p->acc_ms = 0U;
    }
    for (i = 0U; i < dev->count; ++i)
    {
        dev->pixels[i] = rgbled_fire_palette(p->work[i]);
    }
    return RGBLED_OK;
}
#endif

/* ══════════════════════════════════════════════════════════════════════════
 * 特效 ID 注册表（const，固定 ID，裁剪不移位）
 * ══════════════════════════════════════════════════════════════════════════ */

typedef struct
{
    uint8_t             id;   /**< 固定特效 ID */
    rgbled_effect_fn_t  fn;   /**< 特效回调，NULL 表示哨兵/不可用 */
} rgbled_effect_entry_t;

static const rgbled_effect_entry_t rgbled_effect_table[] = {
#if RGBLED_ENABLE_EFFECT_STATIC
    { (uint8_t)RGBLED_EFFECT_STATIC,        rgbled_effect_static },
#endif
#if RGBLED_ENABLE_EFFECT_BREATHE
    { (uint8_t)RGBLED_EFFECT_BREATHE,       rgbled_effect_breathe_ex },
#endif
#if RGBLED_ENABLE_EFFECT_RAINBOW && RGBLED_ENABLE_HSV
    { (uint8_t)RGBLED_EFFECT_RAINBOW,       rgbled_effect_rainbow },
#endif
#if RGBLED_ENABLE_EFFECT_WIPE
    { (uint8_t)RGBLED_EFFECT_WIPE,          rgbled_effect_wipe },
#endif
#if RGBLED_ENABLE_EFFECT_CHASE
    { (uint8_t)RGBLED_EFFECT_CHASE,         rgbled_effect_chase },
#endif
#if RGBLED_ENABLE_EFFECT_THEATER
    { (uint8_t)RGBLED_EFFECT_THEATER,       rgbled_effect_theater },
#endif
#if RGBLED_ENABLE_EFFECT_SCANNER
    { (uint8_t)RGBLED_EFFECT_SCANNER,       rgbled_effect_scanner },
#endif
#if RGBLED_ENABLE_EFFECT_COMET
    { (uint8_t)RGBLED_EFFECT_COMET,         rgbled_effect_comet },
#endif
#if RGBLED_ENABLE_EFFECT_TWINKLE
    { (uint8_t)RGBLED_EFFECT_TWINKLE,       rgbled_effect_twinkle },
#endif
#if RGBLED_ENABLE_EFFECT_TWINKLE_FADE
    { (uint8_t)RGBLED_EFFECT_TWINKLE_FADE,  rgbled_effect_twinkle_fade },
#endif
#if RGBLED_ENABLE_EFFECT_BLINK
    { (uint8_t)RGBLED_EFFECT_BLINK,         rgbled_effect_blink },
#endif
#if RGBLED_ENABLE_EFFECT_STROBE
    { (uint8_t)RGBLED_EFFECT_STROBE,        rgbled_effect_strobe },
#endif
#if RGBLED_ENABLE_EFFECT_RUNNING
    { (uint8_t)RGBLED_EFFECT_RUNNING,       rgbled_effect_running },
#endif
#if RGBLED_ENABLE_EFFECT_GRADIENT
    { (uint8_t)RGBLED_EFFECT_GRADIENT,      rgbled_effect_gradient },
#endif
#if RGBLED_ENABLE_EFFECT_FADE
    { (uint8_t)RGBLED_EFFECT_FADE,          rgbled_effect_fade },
#endif
#if RGBLED_ENABLE_EFFECT_FIRE
    { (uint8_t)RGBLED_EFFECT_FIRE,          rgbled_effect_fire },
#endif
#if RGBLED_ENABLE_EFFECT_RAINBOW_CHASE && RGBLED_ENABLE_HSV
    { (uint8_t)RGBLED_EFFECT_RAINBOW_CHASE, rgbled_effect_rainbow_chase },
#endif
    /* 哨兵：保证表非空（全部特效裁剪时仍可编译），find 跳过 NULL fn。 */
    { (uint8_t)RGBLED_EFFECT_CUSTOM,        NULL }
};

rgbled_effect_fn_t rgbled_effect_find(rgbled_effect_id_t id)
{
    size_t i;
    for (i = 0U; i < (sizeof(rgbled_effect_table) / sizeof(rgbled_effect_table[0]));
         ++i)
    {
        if ((rgbled_effect_table[i].id == (uint8_t)id) &&
            (rgbled_effect_table[i].fn != NULL))
        {
            return rgbled_effect_table[i].fn;
        }
    }
    return NULL;
}

rgbled_result_t rgbled_set_effect_id(rgbled_dev_t *dev, rgbled_effect_id_t id,
                                     void *ctx)
{
    rgbled_effect_fn_t fn;
    if (dev == NULL)
    {
        return RGBLED_ERR_PARAM;
    }
    if (dev->initialized == 0U)
    {
        return RGBLED_ERR_NOT_READY;
    }
    fn = rgbled_effect_find(id);
    if (fn == NULL)
    {
        return RGBLED_ERR_NOT_SUPPORTED;
    }
    return rgbled_set_effect(dev, fn, ctx);
}

#endif /* RGBLED_ENABLE_EFFECTS */