/**
 * @file    test_rgbled.c
 * @brief   rgbled 库宿主机逻辑测试（纯 C99，零平台依赖）
 * @details 用 mock io 回调 + 断言覆盖核心 API、内置特效、ID 注册表与通讯
 *          命令分发。各特效/ctrl 测试用对应 conf 宏包裹，可在任意裁剪配置
 *          下编译。
 *
 *          编译运行（任意 native 编译器，示例）：
 *            gcc -std=c99 -Wall -Wextra -I.. test_rgbled.c ../rgbled.c \
 *                ../rgbled_effects.c ../rgbled_ctrl.c -o test_rgbled
 *          全特效 + ctrl 配置追加：
 *            -DRGBLED_ENABLE_CTRL=1 -DRGBLED_ENABLE_EFFECT_WIPE=1 ...（见 README）
 *
 * @note    本文件仅供宿主机验证，不参与固件编译。
 * @author  Maiooo
 * @version 1.2.0
 * @date    2026-11-27
 */

#include "rgbled.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ══════════════════════════════════════════════════════════════════════════
 * 断言与 mock io
 * ══════════════════════════════════════════════════════════════════════════ */

static int g_checks = 0;

#define CHECK(cond)                                                          \
    do {                                                                     \
        ++g_checks;                                                          \
        if (!(cond)) {                                                       \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);           \
            exit(1);                                                         \
        }                                                                    \
    } while (0)

#define MAXN 64

static uint8_t  g_tx[3 * MAXN];
static uint32_t g_txlen;
static int      g_latch;
static int      g_lock;
static int      g_unlock;
static int      g_write_fail;
static int      g_latch_fail;

static int mock_write(void *ctx, const uint8_t *data, uint32_t length)
{
    uint32_t i;
    (void)ctx;
    if (g_write_fail) { return RGBLED_IO_ERROR; }
    if ((g_txlen + length) > (uint32_t)sizeof(g_tx)) { return RGBLED_IO_ERROR; }
    for (i = 0U; i < length; ++i) { g_tx[g_txlen++] = data[i]; }
    return RGBLED_IO_OK;
}

static int mock_latch(void *ctx, uint32_t delay_us)
{
    (void)ctx; (void)delay_us;
    if (g_latch_fail) { return RGBLED_IO_ERROR; }
    ++g_latch;
    return RGBLED_IO_OK;
}

static void mock_lock(void *ctx)   { (void)ctx; ++g_lock; }
static void mock_unlock(void *ctx) { (void)ctx; ++g_unlock; }

static rgbled_io_t g_io = { mock_write, mock_latch, mock_lock, mock_unlock };

static rgbled_color_t g_px[MAXN];
static rgbled_dev_t   g_dev;

static void setup(uint16_t n)
{
    g_txlen = 0U; g_latch = 0; g_lock = 0; g_unlock = 0;
    g_write_fail = 0; g_latch_fail = 0;
    CHECK(rgbled_init(&g_dev, g_px, n, &g_io, NULL) == RGBLED_OK);
}

#if RGBLED_ENABLE_EFFECTS
/* 推进 n 帧，时基从 start 起每帧 +step。 */
static void run_frames(uint32_t start, uint32_t step, int n)
{
    int i;
    for (i = 0; i < n; ++i)
    {
        CHECK(rgbled_update(&g_dev, start + (uint32_t)i * step) == RGBLED_OK);
    }
}

static int any_nonzero(void)
{
    uint16_t i;
    for (i = 0U; i < g_dev.count; ++i)
    {
        if ((g_px[i].r != 0U) || (g_px[i].g != 0U) || (g_px[i].b != 0U))
        {
            return 1;
        }
    }
    return 0;
}
#endif

#if RGBLED_ENABLE_CTRL && RGBLED_ENABLE_EFFECTS
static rgbled_result_t my_custom_effect(rgbled_dev_t *dev, uint32_t now_ms,
                                        uint32_t elapsed_ms, void *ctx)
{
    (void)now_ms; (void)elapsed_ms; (void)ctx;
    return rgbled_fill(dev, rgbled_color(9U, 9U, 9U));
}
#endif

/* ══════════════════════════════════════════════════════════════════════════
 * 核心 API 测试
 * ══════════════════════════════════════════════════════════════════════════ */

static void test_core(void)
{
    rgbled_color_t c;
    uint8_t b;

    /* init 参数校验 */
    CHECK(rgbled_init(NULL, g_px, 8, &g_io, NULL) == RGBLED_ERR_PARAM);
    CHECK(rgbled_init(&g_dev, NULL, 8, &g_io, NULL) == RGBLED_ERR_PARAM);
    CHECK(rgbled_init(&g_dev, g_px, 0, &g_io, NULL) == RGBLED_ERR_PARAM);
    CHECK(rgbled_init(&g_dev, g_px, 8, NULL, NULL) == RGBLED_ERR_PARAM);
    {
        /* lock/unlock 必须成对提供 */
        rgbled_io_t only_lock = { mock_write, mock_latch, mock_lock, NULL };
        rgbled_io_t only_unlock = { mock_write, mock_latch, NULL, mock_unlock };
        CHECK(rgbled_init(&g_dev, g_px, 8, &only_lock, NULL)
              == RGBLED_ERR_PARAM);
        CHECK(rgbled_init(&g_dev, g_px, 8, &only_unlock, NULL)
              == RGBLED_ERR_PARAM);
    }

    setup(8);
    /* init 清零缓冲 */
    CHECK(rgbled_get_pixel(&g_dev, 0, &c) == RGBLED_OK);
    CHECK((c.r == 0U) && (c.g == 0U) && (c.b == 0U));

    /* set/get pixel + 越界 */
    CHECK(rgbled_set_pixel(&g_dev, 3, rgbled_color(10U, 20U, 30U)) == RGBLED_OK);
    CHECK(rgbled_get_pixel(&g_dev, 3, &c) == RGBLED_OK);
    CHECK((c.r == 10U) && (c.g == 20U) && (c.b == 30U));
    CHECK(rgbled_set_pixel(&g_dev, 8, rgbled_color(1U, 1U, 1U)) == RGBLED_ERR_PARAM);
    CHECK(rgbled_get_pixel(&g_dev, 8, &c) == RGBLED_ERR_PARAM);

    /* fill / clear */
    CHECK(rgbled_fill(&g_dev, rgbled_color(5U, 6U, 7U)) == RGBLED_OK);
    CHECK(rgbled_get_pixel(&g_dev, 7, &c) == RGBLED_OK);
    CHECK((c.r == 5U) && (c.g == 6U) && (c.b == 7U));
    CHECK(rgbled_clear(&g_dev) == RGBLED_OK);
    CHECK(rgbled_get_pixel(&g_dev, 0, &c) == RGBLED_OK);
    CHECK((c.r == 0U) && (c.g == 0U) && (c.b == 0U));

    /* brightness */
    CHECK(rgbled_set_brightness(&g_dev, 128U) == RGBLED_OK);
    CHECK(rgbled_get_brightness(&g_dev, &b) == RGBLED_OK);
    CHECK(b == 128U);

    /* show：字节序 + 亮度缩放（255*128/255=128） */
    CHECK(rgbled_set_pixel(&g_dev, 0, rgbled_color(255U, 255U, 255U)) == RGBLED_OK);
    g_txlen = 0U;
    CHECK(rgbled_show(&g_dev) == RGBLED_OK);
    CHECK(g_txlen == 24U);          /* 8 灯 * 3 字节 */
    CHECK(g_latch == 1);
    CHECK(g_lock == 1);
    CHECK(g_unlock == 1);
    CHECK(g_tx[0] == 128U);         /* 首通道缩放后 */
    /* 通道顺序 */
    CHECK(rgbled_set_brightness(&g_dev, 255U) == RGBLED_OK);
    CHECK(rgbled_set_pixel(&g_dev, 0, rgbled_color(10U, 20U, 30U)) == RGBLED_OK);
    g_txlen = 0U;
    CHECK(rgbled_show(&g_dev) == RGBLED_OK);
#if RGBLED_COLOR_ORDER == RGBLED_ORDER_GRB
    CHECK((g_tx[0] == 20U) && (g_tx[1] == 10U) && (g_tx[2] == 30U));
#else
    CHECK((g_tx[0] == 10U) && (g_tx[1] == 20U) && (g_tx[2] == 30U));
#endif

    /* io 失败路径：lock/unlock 成对 + last_io_error */
    g_write_fail = 1;
    CHECK(rgbled_show(&g_dev) == RGBLED_ERR_IO);
    CHECK(rgbled_get_last_io_error(&g_dev) == RGBLED_IO_ERROR);
    CHECK(rgbled_get_last_io_error(NULL) == RGBLED_IO_ERROR);
    CHECK(g_lock == g_unlock);
    g_write_fail = 0;
    g_latch_fail = 1;
    CHECK(rgbled_show(&g_dev) == RGBLED_ERR_IO);
    CHECK(g_lock == g_unlock);
    g_latch_fail = 0;
    CHECK(rgbled_show(&g_dev) == RGBLED_OK);
    CHECK(rgbled_get_last_io_error(&g_dev) == RGBLED_IO_OK);

    {
        /* 留一个失败状态给 deinit，用来验证 deinit 会复位 last_io_error */
        g_write_fail = 1;
        CHECK(rgbled_show(&g_dev) == RGBLED_ERR_IO);
        CHECK(rgbled_get_last_io_error(&g_dev) == RGBLED_IO_ERROR);
        g_write_fail = 0;
    }

    /* 未初始化 */
    CHECK(rgbled_deinit(&g_dev) == RGBLED_OK);
    CHECK(rgbled_set_pixel(&g_dev, 0, rgbled_color(1U, 1U, 1U)) == RGBLED_ERR_NOT_READY);
    CHECK(rgbled_show(&g_dev) == RGBLED_ERR_NOT_READY);

    /* deinit 复位最近 io 错误（此前刚发生过 write 失败） */
    CHECK(rgbled_get_last_io_error(&g_dev) == RGBLED_IO_OK);

    /* 颜色工具 */
    CHECK(rgbled_color_scale(rgbled_color(255U, 255U, 255U), 0U).r == 0U);
    CHECK(rgbled_color_scale(rgbled_color(255U, 255U, 255U), 255U).r == 255U);
    CHECK(rgbled_color_mix(rgbled_color(0U, 0U, 0U),
                           rgbled_color(255U, 255U, 255U), 255U).r == 255U);
#if RGBLED_ENABLE_HSV
    {
        rgbled_hsv_t hsv = { 0U, 255U, 255U };
        rgbled_color_t red = rgbled_color_from_hsv(hsv);
        CHECK((red.r == 255U) && (red.g == 0U) && (red.b == 0U));
    }
#endif
}

/* ══════════════════════════════════════════════════════════════════════════
 * 特效测试
 * ══════════════════════════════════════════════════════════════════════════ */

#if RGBLED_ENABLE_EFFECTS
static void test_effects(void)
{
#if RGBLED_ENABLE_EFFECT_STATIC
    {
        rgbled_color_t col = rgbled_color(40U, 50U, 60U);
        setup(8);
        CHECK(rgbled_set_effect(&g_dev, rgbled_effect_static, &col) == RGBLED_OK);
        run_frames(0U, 100U, 3);
        CHECK((g_px[0].r == 40U) && (g_px[0].g == 50U) && (g_px[0].b == 60U));
        CHECK(rgbled_set_effect(&g_dev, rgbled_effect_static, NULL) == RGBLED_OK);
        CHECK(rgbled_update(&g_dev, 0U) == RGBLED_ERR_PARAM);
    }
#endif
#if RGBLED_ENABLE_EFFECT_BREATHE
    {
        rgbled_color_t col = rgbled_color(200U, 100U, 50U);
        rgbled_breathe_params_t bp;
        setup(8);
        /* legacy：now=1000 为波峰，全色 */
        CHECK(rgbled_set_effect(&g_dev, rgbled_effect_breathe, &col) == RGBLED_OK);
        CHECK(rgbled_update(&g_dev, 1000U) == RGBLED_OK);
        CHECK((g_px[0].r == 200U) && (g_px[0].g == 100U) && (g_px[0].b == 50U));
        CHECK(rgbled_update(&g_dev, 2000U) == RGBLED_OK);   /* 波谷全黑 */
        CHECK((g_px[0].r == 0U) && (g_px[0].g == 0U) && (g_px[0].b == 0U));
        /* _ex：NULL 默认白色，可调周期 */
        CHECK(rgbled_set_effect(&g_dev, rgbled_effect_breathe_ex, NULL) == RGBLED_OK);
        CHECK(rgbled_update(&g_dev, 1000U) == RGBLED_OK);
        CHECK(g_px[0].r == 255U);
        bp.color = rgbled_color(10U, 20U, 30U);
        bp.period_ms = 4000U;
        CHECK(rgbled_set_effect(&g_dev, rgbled_effect_breathe_ex, &bp) == RGBLED_OK);
        CHECK(rgbled_update(&g_dev, 2000U) == RGBLED_OK);   /* 4000 周期波峰 */
        CHECK((g_px[0].r == 10U) && (g_px[0].g == 20U) && (g_px[0].b == 30U));
    }
#endif
#if RGBLED_ENABLE_EFFECT_RAINBOW && RGBLED_ENABLE_HSV
    {
        rgbled_rainbow_params_t rp;
        setup(16);
        CHECK(rgbled_set_effect(&g_dev, rgbled_effect_rainbow, NULL) == RGBLED_OK);
        run_frames(0U, 50U, 5);
        CHECK(any_nonzero());
        rp.step_ms = 5U;
        CHECK(rgbled_set_effect(&g_dev, rgbled_effect_rainbow, &rp) == RGBLED_OK);
        run_frames(0U, 50U, 5);
        CHECK(any_nonzero());
    }
#endif
#if RGBLED_ENABLE_EFFECT_WIPE
    {
        rgbled_wipe_params_t p = { {255U,0U,0U}, {0U,0U,255U}, 10U };
        setup(8);
        CHECK(rgbled_set_effect(&g_dev, rgbled_effect_wipe, &p) == RGBLED_OK);
        run_frames(0U, 30U, 20);
        CHECK(any_nonzero());
        CHECK(rgbled_set_effect(&g_dev, rgbled_effect_wipe, NULL) == RGBLED_OK);
        run_frames(0U, 30U, 5);
    }
#endif
#if RGBLED_ENABLE_EFFECT_CHASE
    {
        rgbled_chase_params_t p = { {0U,255U,0U}, {0U,0U,0U}, 10U, 3U };
        setup(8);
        CHECK(rgbled_set_effect(&g_dev, rgbled_effect_chase, &p) == RGBLED_OK);
        run_frames(0U, 30U, 10);
        CHECK(any_nonzero());
    }
#endif
#if RGBLED_ENABLE_EFFECT_THEATER
    {
        setup(9);
        CHECK(rgbled_set_effect(&g_dev, rgbled_effect_theater, NULL) == RGBLED_OK);
        run_frames(0U, 100U, 6);
        CHECK(any_nonzero());
    }
#endif
#if RGBLED_ENABLE_EFFECT_BLINK
    {
        rgbled_blink_params_t p = { {255U,0U,0U}, {0U,255U,0U}, 1000U };
        setup(4);
        CHECK(rgbled_set_effect(&g_dev, rgbled_effect_blink, &p) == RGBLED_OK);
        CHECK(rgbled_update(&g_dev, 0U) == RGBLED_OK);
        CHECK(g_px[0].r == 255U);
        CHECK(rgbled_update(&g_dev, 600U) == RGBLED_OK);
        CHECK(g_px[0].g == 255U);
    }
#endif
#if RGBLED_ENABLE_EFFECT_STROBE
    {
        rgbled_strobe_params_t p = { {255U,255U,255U}, 50U, 950U };
        setup(4);
        CHECK(rgbled_set_effect(&g_dev, rgbled_effect_strobe, &p) == RGBLED_OK);
        CHECK(rgbled_update(&g_dev, 10U) == RGBLED_OK);
        CHECK(g_px[0].r == 255U);
        CHECK(rgbled_update(&g_dev, 200U) == RGBLED_OK);
        CHECK(g_px[0].r == 0U);
    }
#endif
#if RGBLED_ENABLE_EFFECT_RUNNING
    {
        setup(16);
        CHECK(rgbled_set_effect(&g_dev, rgbled_effect_running, NULL) == RGBLED_OK);
        run_frames(0U, 100U, 10);
        CHECK(any_nonzero());
    }
#endif
#if RGBLED_ENABLE_EFFECT_GRADIENT
    {
        rgbled_gradient_params_t p = { {255U,0U,0U}, {0U,0U,255U}, 0U };
        setup(8);
        CHECK(rgbled_set_effect(&g_dev, rgbled_effect_gradient, &p) == RGBLED_OK);
        CHECK(rgbled_update(&g_dev, 0U) == RGBLED_OK);
        CHECK(g_px[0].r == 255U);          /* 起点 color1 */
        CHECK(g_px[7].b == 255U);          /* 终点 color2 */
        /* 流动相位折返：不出现 255→0 硬跳变 */
        {
            rgbled_gradient_params_t q = { {0U,0U,0U}, {255U,255U,255U}, 10U };
            setup(5);
            CHECK(rgbled_set_effect(&g_dev, rgbled_effect_gradient, &q)
                  == RGBLED_OK);
            CHECK(rgbled_update(&g_dev, 100U) == RGBLED_OK);  /* offset = 10 */
            CHECK(g_px[0].r == 10U);
            CHECK(g_px[4].r == 245U);      /* base=255 → 265 折返为 245 */
        }
    }
#endif
#if RGBLED_ENABLE_EFFECT_FADE
    {
        setup(4);
        CHECK(rgbled_set_effect(&g_dev, rgbled_effect_fade, NULL) == RGBLED_OK);
        run_frames(0U, 500U, 8);
        CHECK(any_nonzero());
    }
#endif
#if RGBLED_ENABLE_EFFECT_RAINBOW_CHASE && RGBLED_ENABLE_HSV
    {
        setup(12);
        CHECK(rgbled_set_effect(&g_dev, rgbled_effect_rainbow_chase, NULL) == RGBLED_OK);
        run_frames(0U, 100U, 6);
        CHECK(any_nonzero());

        /* step_ms 必须同时控制色相漂移速度（旧实现写死 20ms） */
        {
            rgbled_rainbow_chase_params_t q;
            rgbled_color_t snap[8];
            uint16_t k;
            memset(&q, 0, sizeof(q));
            q.step_ms = 1000U;
            setup(8);
            CHECK(rgbled_set_effect(&g_dev, rgbled_effect_rainbow_chase, &q)
                  == RGBLED_OK);
            CHECK(rgbled_update(&g_dev, 0U) == RGBLED_OK);
            memcpy(snap, g_px, sizeof(snap));
            CHECK(rgbled_update(&g_dev, 100U) == RGBLED_OK);  /* 仍在同一 step */
            for (k = 0U; k < 8U; ++k)
            {
                CHECK((g_px[k].r == snap[k].r) && (g_px[k].g == snap[k].g) &&
                      (g_px[k].b == snap[k].b));
            }
            CHECK(rgbled_update(&g_dev, 1000U) == RGBLED_OK);
            CHECK(memcmp(snap, g_px, sizeof(snap)) != 0);
        }
    }
#endif

    /* ── 有状态特效（work 缓冲 + 零初始化 params） ── */
#if RGBLED_ENABLE_EFFECT_SCANNER
    {
        static uint8_t work[MAXN];
        rgbled_scanner_params_t p;
        memset(&p, 0, sizeof(p));
        p.color = rgbled_color(0U, 255U, 0U);
        p.work = work;
        setup(16);
        CHECK(rgbled_set_effect(&g_dev, rgbled_effect_scanner, &p) == RGBLED_OK);
        run_frames(0U, 40U, 40);
        CHECK(any_nonzero());
        CHECK(p.started == 1U);
        /* work=NULL 报错 */
        p.work = NULL;
        CHECK(rgbled_update(&g_dev, 2000U) == RGBLED_ERR_PARAM);
    }
#endif
#if RGBLED_ENABLE_EFFECT_COMET
    {
        static uint8_t work[MAXN];
        rgbled_comet_params_t p;
        memset(&p, 0, sizeof(p));
        p.color = rgbled_color(0U, 0U, 255U);
        p.comets = 3U;
        p.work = work;
        setup(16);
        CHECK(rgbled_set_effect(&g_dev, rgbled_effect_comet, &p) == RGBLED_OK);
        run_frames(0U, 40U, 40);
        CHECK(any_nonzero());
    }
#endif
#if RGBLED_ENABLE_EFFECT_TWINKLE
    {
        static uint8_t work[MAXN];
        rgbled_twinkle_params_t p;
        memset(&p, 0, sizeof(p));
        p.color = rgbled_color(255U, 255U, 0U);
        p.density = 200U;
        p.work = work;
        setup(16);
        CHECK(rgbled_set_effect(&g_dev, rgbled_effect_twinkle, &p) == RGBLED_OK);
        run_frames(0U, 40U, 60);
        CHECK(any_nonzero());
    }
#endif
#if RGBLED_ENABLE_EFFECT_TWINKLE_FADE
    {
        static uint8_t work[MAXN];
        rgbled_twinkle_fade_params_t p;
        memset(&p, 0, sizeof(p));
        p.density = 200U;
        p.work = work;
        setup(16);
        CHECK(rgbled_set_effect(&g_dev, rgbled_effect_twinkle_fade, &p) == RGBLED_OK);
        run_frames(0U, 40U, 60);
        CHECK(any_nonzero());
    }
#endif
#if RGBLED_ENABLE_EFFECT_FIRE
    {
        static uint8_t work[MAXN];
        rgbled_fire_params_t p;
        memset(&p, 0, sizeof(p));
        p.sparking = 200U;
        p.work = work;
        setup(16);
        CHECK(rgbled_set_effect(&g_dev, rgbled_effect_fire, &p) == RGBLED_OK);
        run_frames(0U, 40U, 60);
        CHECK(any_nonzero());
    }
#endif

    /* ── count=1 边界 + 计时器回绕 ── */
    setup(1);
#if RGBLED_ENABLE_EFFECT_STATIC
    {
        rgbled_color_t col = rgbled_color(7U, 8U, 9U);
        CHECK(rgbled_set_effect(&g_dev, rgbled_effect_static, &col) == RGBLED_OK);
        CHECK(rgbled_update(&g_dev, 0xFFFFFFF0U) == RGBLED_OK);
        CHECK(rgbled_update(&g_dev, 0x10U) == RGBLED_OK);   /* 回绕 */
        CHECK(g_px[0].r == 7U);
    }
#endif
#if RGBLED_ENABLE_EFFECT_SCANNER
    {
        static uint8_t work1[1];
        rgbled_scanner_params_t p;
        memset(&p, 0, sizeof(p));
        p.color = rgbled_color(1U, 2U, 3U);
        p.work = work1;
        CHECK(rgbled_set_effect(&g_dev, rgbled_effect_scanner, &p) == RGBLED_OK);
        run_frames(0U, 40U, 20);           /* count=1 不越界 */
        CHECK(rgbled_update(&g_dev, 0xFFFFFFF0U) == RGBLED_OK);
        CHECK(rgbled_update(&g_dev, 0x20U) == RGBLED_OK);
    }
#endif

    /* ── ID 注册表 ── */
    setup(8);
    {
        rgbled_color_t col = rgbled_color(1U, 2U, 3U);
        CHECK(rgbled_set_effect_id(&g_dev, RGBLED_EFFECT_STATIC, &col) == RGBLED_OK);
        CHECK(rgbled_update(&g_dev, 0U) == RGBLED_OK);
        CHECK(g_px[0].r == 1U);
        /* 非法 ID */
        CHECK(rgbled_set_effect_id(&g_dev, (rgbled_effect_id_t)200, NULL)
              == RGBLED_ERR_NOT_SUPPORTED);
        CHECK(rgbled_effect_find((rgbled_effect_id_t)200) == NULL);
        /* 裁剪 ID 行为随配置 */
#if RGBLED_ENABLE_EFFECT_WIPE
        CHECK(rgbled_effect_find(RGBLED_EFFECT_WIPE) != NULL);
#else
        CHECK(rgbled_effect_find(RGBLED_EFFECT_WIPE) == NULL);
        CHECK(rgbled_set_effect_id(&g_dev, RGBLED_EFFECT_WIPE, NULL)
              == RGBLED_ERR_NOT_SUPPORTED);
#endif
        /* 未初始化 */
        CHECK(rgbled_deinit(&g_dev) == RGBLED_OK);
        CHECK(rgbled_set_effect_id(&g_dev, RGBLED_EFFECT_STATIC, &col)
              == RGBLED_ERR_NOT_READY);
    }
}
#endif /* RGBLED_ENABLE_EFFECTS */

/* ══════════════════════════════════════════════════════════════════════════
 * 通讯控制测试
 * ══════════════════════════════════════════════════════════════════════════ */

#if RGBLED_ENABLE_CTRL && RGBLED_ENABLE_EFFECTS
static void test_ctrl(void)
{
    static rgbled_ctrl_t ctrl;
    static uint8_t work[MAXN];
    rgbled_cmd_t cmd;
    rgbled_status_t st;

    setup(16);
    CHECK(rgbled_ctrl_init(&ctrl, &g_dev, work, sizeof(work)) == RGBLED_OK);
    CHECK(rgbled_ctrl_init(NULL, &g_dev, work, sizeof(work)) == RGBLED_ERR_PARAM);

    /* SET_BRIGHTNESS */
    memset(&cmd, 0, sizeof(cmd));
    cmd.cmd = RGBLED_CMD_SET_BRIGHTNESS;
    cmd.brightness = 100U;
    CHECK(rgbled_ctrl_exec(&ctrl, &cmd, NULL) == RGBLED_OK);
    CHECK(g_dev.brightness == 100U);

    /* SET_COLOR */
    cmd.cmd = RGBLED_CMD_SET_COLOR;
    cmd.color1 = rgbled_color(11U, 22U, 33U);
    CHECK(rgbled_ctrl_exec(&ctrl, &cmd, NULL) == RGBLED_OK);
    CHECK((g_px[0].r == 11U) && (g_px[0].g == 22U) && (g_px[0].b == 33U));

    /* SET_EFFECT (static) + GET_STATUS */
    cmd.cmd = RGBLED_CMD_SET_EFFECT;
    cmd.effect_id = (uint8_t)RGBLED_EFFECT_STATIC;
    cmd.color1 = rgbled_color(44U, 55U, 66U);
    CHECK(rgbled_ctrl_exec(&ctrl, &cmd, NULL) == RGBLED_OK);
    CHECK(rgbled_update(&g_dev, 0U) == RGBLED_OK);
    CHECK(g_px[0].r == 44U);
    cmd.cmd = RGBLED_CMD_GET_STATUS;
    CHECK(rgbled_ctrl_exec(&ctrl, &cmd, &st) == RGBLED_OK);
    CHECK(st.effect_id == (uint8_t)RGBLED_EFFECT_STATIC);
    CHECK(st.count == 16U);
    CHECK(st.brightness == 100U);
    CHECK(st.effect_enabled == 1U);
    CHECK(rgbled_ctrl_exec(&ctrl, &cmd, NULL) == RGBLED_ERR_PARAM);  /* 缺 status */

    /* STOP → 状态 CUSTOM */
    cmd.cmd = RGBLED_CMD_STOP;
    CHECK(rgbled_ctrl_exec(&ctrl, &cmd, NULL) == RGBLED_OK);
    cmd.cmd = RGBLED_CMD_GET_STATUS;
    CHECK(rgbled_ctrl_exec(&ctrl, &cmd, &st) == RGBLED_OK);
    CHECK(st.effect_enabled == 0U);
    CHECK(st.effect_id == (uint8_t)RGBLED_EFFECT_CUSTOM);

    /* 非法命令 */
    cmd.cmd = 99U;
    CHECK(rgbled_ctrl_exec(&ctrl, &cmd, NULL) == RGBLED_ERR_PARAM);

    /* 非法/裁剪特效 ID */
    cmd.cmd = RGBLED_CMD_SET_EFFECT;
    cmd.effect_id = 200U;
    CHECK(rgbled_ctrl_exec(&ctrl, &cmd, NULL) == RGBLED_ERR_NOT_SUPPORTED);

    /* 外部 set_effect → GET_STATUS 上报 CUSTOM */
    CHECK(rgbled_set_effect(&g_dev, my_custom_effect, NULL) == RGBLED_OK);
    cmd.cmd = RGBLED_CMD_GET_STATUS;
    CHECK(rgbled_ctrl_exec(&ctrl, &cmd, &st) == RGBLED_OK);
    CHECK(st.effect_id == (uint8_t)RGBLED_EFFECT_CUSTOM);
    CHECK(st.effect_enabled == 1U);

    /* 有状态特效：work 充足成功，不足报错 */
#if RGBLED_ENABLE_EFFECT_SCANNER
    cmd.cmd = RGBLED_CMD_SET_EFFECT;
    cmd.effect_id = (uint8_t)RGBLED_EFFECT_SCANNER;
    cmd.color1 = rgbled_color(0U, 255U, 0U);
    CHECK(rgbled_ctrl_exec(&ctrl, &cmd, NULL) == RGBLED_OK);
    run_frames(0U, 40U, 20);
    CHECK(any_nonzero());
    {
        static rgbled_ctrl_t ctrl2;
        CHECK(rgbled_ctrl_init(&ctrl2, &g_dev, NULL, 0U) == RGBLED_OK);
        CHECK(rgbled_ctrl_exec(&ctrl2, &cmd, NULL) == RGBLED_ERR_PARAM);
    }
#endif

    /* 通用参数映射：chase size 来自 extra */
#if RGBLED_ENABLE_EFFECT_CHASE
    cmd.cmd = RGBLED_CMD_SET_EFFECT;
    cmd.effect_id = (uint8_t)RGBLED_EFFECT_CHASE;
    cmd.color1 = rgbled_color(255U, 0U, 0U);
    cmd.extra = 2U;
    cmd.speed_ms = 10U;
    CHECK(rgbled_ctrl_exec(&ctrl, &cmd, NULL) == RGBLED_OK);
    CHECK(ctrl.p.chase.size == 2U);
    CHECK(ctrl.p.chase.step_ms == 10U);
#endif

    /* strobe 的 off_ms 不得继承上一特效的 union 残留字节 */
#if RGBLED_ENABLE_EFFECT_STROBE && RGBLED_ENABLE_EFFECT_THEATER
    memset(&cmd, 0, sizeof(cmd));
    cmd.cmd = RGBLED_CMD_SET_EFFECT;
    cmd.effect_id = (uint8_t)RGBLED_EFFECT_THEATER;
    cmd.speed_ms = 80U;
    CHECK(rgbled_ctrl_exec(&ctrl, &cmd, NULL) == RGBLED_OK);
    CHECK(ctrl.p.theater.step_ms == 80U);
    cmd.effect_id = (uint8_t)RGBLED_EFFECT_STROBE;
    CHECK(rgbled_ctrl_exec(&ctrl, &cmd, NULL) == RGBLED_OK);
    CHECK(ctrl.p.strobe.on_ms == 80U);
    CHECK(ctrl.p.strobe.off_ms == 0U);      /* 0 → 走特效默认 950 */
#endif

    /* dev 被 deinit 后：不得继续写 params，也不得返回陈旧状态 */
    CHECK(rgbled_deinit(&g_dev) == RGBLED_OK);
    memset(&cmd, 0, sizeof(cmd));
    cmd.cmd = RGBLED_CMD_SET_EFFECT;
    cmd.effect_id = (uint8_t)RGBLED_EFFECT_STATIC;
    CHECK(rgbled_ctrl_exec(&ctrl, &cmd, NULL) == RGBLED_ERR_NOT_READY);
    cmd.cmd = RGBLED_CMD_GET_STATUS;
    CHECK(rgbled_ctrl_exec(&ctrl, &cmd, &st) == RGBLED_ERR_NOT_READY);
    setup(16);                              /* 恢复，供后续用例 */

    /* 未初始化 ctrl */
    CHECK(rgbled_ctrl_deinit(&ctrl) == RGBLED_OK);
    cmd.cmd = RGBLED_CMD_GET_STATUS;
    CHECK(rgbled_ctrl_exec(&ctrl, &cmd, &st) == RGBLED_ERR_NOT_READY);
}
#endif /* RGBLED_ENABLE_CTRL && RGBLED_ENABLE_EFFECTS */

/* ══════════════════════════════════════════════════════════════════════════
 * main
 * ══════════════════════════════════════════════════════════════════════════ */

int main(void)
{
    test_core();
#if RGBLED_ENABLE_EFFECTS
    test_effects();
#endif
#if RGBLED_ENABLE_CTRL && RGBLED_ENABLE_EFFECTS
    test_ctrl();
#endif
    printf("ALL TESTS PASSED (%d checks)\n", g_checks);
    return 0;
}