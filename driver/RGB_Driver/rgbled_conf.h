/**
 * @file    rgbled_conf.h
 * @brief   RGB 灯库编译期配置
 * @details 所有配置宏均可用编译器命令行 -D 覆盖，无需修改本文件。
 * @note    仅依赖 C99 预处理器；被本文件裁剪的功能，对应公共 API
 *          声明与实现一并从编译单元消失。
 * @author  Maiooo
 * @version 1.2.0
 * @date    2026-11-27
 */

#ifndef RGBLED_CONF_H
#define RGBLED_CONF_H

/* 颜色字节顺序选项常量（非用户配置，勿用 -D 覆盖）。 */
#define RGBLED_ORDER_RGB       0    /**< 字节序 R,G,B：先发红色通道 */
#define RGBLED_ORDER_GRB       1    /**< 字节序 G,R,B：先发绿色通道（WS2812 常用） */

/* 颜色字节在底层数据流中的顺序，按灯珠型号选择。 */
#ifndef RGBLED_COLOR_ORDER
#define RGBLED_COLOR_ORDER     RGBLED_ORDER_GRB    /**< 通道发送顺序，取 RGBLED_ORDER_* 之一 */
#endif

/* 关闭后可移除对应颜色工具，进一步缩小代码体积。 */
#ifndef RGBLED_ENABLE_HSV
#define RGBLED_ENABLE_HSV       1  /**< 置 1 编译 HSV 转 RGB 工具与彩虹类特效，置 0 裁剪 */
#endif

#ifndef RGBLED_ENABLE_EFFECTS
#define RGBLED_ENABLE_EFFECTS   1  /**< 置 1 编译特效接口与内置特效，置 0 裁剪全部特效 */
#endif

#ifndef RGBLED_LATCH_US
#define RGBLED_LATCH_US         80U    /**< 默认复位/锁存保持时间，单位微秒（WS2812 要求大于 50） */
#endif

/* ══════════════════════════════════════════════════════════════════════════
 * 内置特效逐项裁剪宏
 * ──────────────────────────────────────────────────────────────────────────
 * 每个特效一个开关，受总开关 RGBLED_ENABLE_EFFECTS 约束：
 *   EFFECTS=0 时全部特效（含下方所有宏）一律裁剪。
 * 默认仅开启原有 3 个参考特效（STATIC/BREATHE/RAINBOW=1），
 * 其余新增特效默认 0，需要时显式置 1（或 -D 覆盖）以节省 flash。
 *
 * 依赖规则：
 *   RAINBOW / RAINBOW_CHASE 依赖 HSV，RGBLED_ENABLE_HSV=0 时二者一并裁剪，
 *   无论其自身宏为何值。
 *
 * 特效 ID 为固定枚举值（见 rgbled_effects.h），裁剪某特效不会使其余
 * 特效 ID 移位；被裁剪的 ID 经 rgbled_set_effect_id()/ctrl 返回
 * RGBLED_ERR_NOT_SUPPORTED。
 * ══════════════════════════════════════════════════════════════════════════ */

#ifndef RGBLED_ENABLE_EFFECT_STATIC
#define RGBLED_ENABLE_EFFECT_STATIC        1  /**< 静态单色（ctx 指向 rgbled_color_t，必选） */
#endif

#ifndef RGBLED_ENABLE_EFFECT_BREATHE
#define RGBLED_ENABLE_EFFECT_BREATHE       1  /**< 呼吸（legacy 色指针 + 可调周期 _ex 入口） */
#endif

#ifndef RGBLED_ENABLE_EFFECT_RAINBOW
#define RGBLED_ENABLE_EFFECT_RAINBOW       1  /**< 整带流动彩虹（依赖 HSV） */
#endif

#ifndef RGBLED_ENABLE_EFFECT_WIPE
#define RGBLED_ENABLE_EFFECT_WIPE          0  /**< 双色乒乓流水填充 */
#endif

#ifndef RGBLED_ENABLE_EFFECT_CHASE
#define RGBLED_ENABLE_EFFECT_CHASE         0  /**< 色块追逐 */
#endif

#ifndef RGBLED_ENABLE_EFFECT_THEATER
#define RGBLED_ENABLE_EFFECT_THEATER       0  /**< 跑马灯（每 3 颗一组行进） */
#endif

#ifndef RGBLED_ENABLE_EFFECT_SCANNER
#define RGBLED_ENABLE_EFFECT_SCANNER       0  /**< 来回扫描 + 余晖（有状态，需 work 缓冲） */
#endif

#ifndef RGBLED_ENABLE_EFFECT_COMET
#define RGBLED_ENABLE_EFFECT_COMET         0  /**< 彗星拖尾（有状态，comets>1 即多彗星） */
#endif

#ifndef RGBLED_ENABLE_EFFECT_TWINKLE
#define RGBLED_ENABLE_EFFECT_TWINKLE       0  /**< 固定色随机星闪（有状态） */
#endif

#ifndef RGBLED_ENABLE_EFFECT_TWINKLE_FADE
#define RGBLED_ENABLE_EFFECT_TWINKLE_FADE  0  /**< 随机彩色星闪淡出（有状态） */
#endif

#ifndef RGBLED_ENABLE_EFFECT_BLINK
#define RGBLED_ENABLE_EFFECT_BLINK         0  /**< 双色交替闪变 */
#endif

#ifndef RGBLED_ENABLE_EFFECT_STROBE
#define RGBLED_ENABLE_EFFECT_STROBE        0  /**< 爆闪（短亮长灭） */
#endif

#ifndef RGBLED_ENABLE_EFFECT_RUNNING
#define RGBLED_ENABLE_EFFECT_RUNNING       0  /**< 正弦波浪运行灯 */
#endif

#ifndef RGBLED_ENABLE_EFFECT_GRADIENT
#define RGBLED_ENABLE_EFFECT_GRADIENT      0  /**< 双色渐变（可选缓慢流动） */
#endif

#ifndef RGBLED_ENABLE_EFFECT_FADE
#define RGBLED_ENABLE_EFFECT_FADE          0  /**< 双色交叉往返渐变 */
#endif

#ifndef RGBLED_ENABLE_EFFECT_FIRE
#define RGBLED_ENABLE_EFFECT_FIRE          0  /**< 火焰模拟（有状态，整数热扩散） */
#endif

#ifndef RGBLED_ENABLE_EFFECT_RAINBOW_CHASE
#define RGBLED_ENABLE_EFFECT_RAINBOW_CHASE 0  /**< 彩虹跑马（依赖 HSV） */
#endif

/* ══════════════════════════════════════════════════════════════════════════
 * 通讯控制模块（无协议层）
 * ──────────────────────────────────────────────────────────────────────────
 * 置 1 编译 rgbled_ctrl 命令分发模块：应用自行解析 BLE/UART/USB 帧后填
 * rgbled_cmd_t，调用 rgbled_ctrl_exec() 执行；返回码即 ACK 结果，由应用
 * 回传。库不做帧解析、不持有 tx 回调。受 RGBLED_ENABLE_EFFECTS 约束：
 * RGBLED_ENABLE_EFFECTS=0 时本模块随特效静默裁剪（无声明也无实现）。
 * ══════════════════════════════════════════════════════════════════════════ */

#ifndef RGBLED_ENABLE_CTRL
#define RGBLED_ENABLE_CTRL      0  /**< 置 1 编译通讯命令分发模块，置 0 裁剪 */
#endif

/* ══════════════════════════════════════════════════════════════════════════
 * 配置合法性校验
 * ══════════════════════════════════════════════════════════════════════════ */

#if (RGBLED_COLOR_ORDER != RGBLED_ORDER_RGB) && \
    (RGBLED_COLOR_ORDER != RGBLED_ORDER_GRB)
#error "RGBLED_COLOR_ORDER must be RGBLED_ORDER_RGB or RGBLED_ORDER_GRB"
#endif

#if (RGBLED_ENABLE_HSV != 0) && (RGBLED_ENABLE_HSV != 1)
#error "RGBLED_ENABLE_HSV must be 0 or 1"
#endif

#if (RGBLED_ENABLE_EFFECTS != 0) && (RGBLED_ENABLE_EFFECTS != 1)
#error "RGBLED_ENABLE_EFFECTS must be 0 or 1"
#endif

#if (RGBLED_ENABLE_EFFECT_STATIC != 0) && (RGBLED_ENABLE_EFFECT_STATIC != 1)
#error "RGBLED_ENABLE_EFFECT_STATIC must be 0 or 1"
#endif

#if (RGBLED_ENABLE_EFFECT_BREATHE != 0) && (RGBLED_ENABLE_EFFECT_BREATHE != 1)
#error "RGBLED_ENABLE_EFFECT_BREATHE must be 0 or 1"
#endif

#if (RGBLED_ENABLE_EFFECT_RAINBOW != 0) && (RGBLED_ENABLE_EFFECT_RAINBOW != 1)
#error "RGBLED_ENABLE_EFFECT_RAINBOW must be 0 or 1"
#endif

#if (RGBLED_ENABLE_EFFECT_WIPE != 0) && (RGBLED_ENABLE_EFFECT_WIPE != 1)
#error "RGBLED_ENABLE_EFFECT_WIPE must be 0 or 1"
#endif

#if (RGBLED_ENABLE_EFFECT_CHASE != 0) && (RGBLED_ENABLE_EFFECT_CHASE != 1)
#error "RGBLED_ENABLE_EFFECT_CHASE must be 0 or 1"
#endif

#if (RGBLED_ENABLE_EFFECT_THEATER != 0) && (RGBLED_ENABLE_EFFECT_THEATER != 1)
#error "RGBLED_ENABLE_EFFECT_THEATER must be 0 or 1"
#endif

#if (RGBLED_ENABLE_EFFECT_SCANNER != 0) && (RGBLED_ENABLE_EFFECT_SCANNER != 1)
#error "RGBLED_ENABLE_EFFECT_SCANNER must be 0 or 1"
#endif

#if (RGBLED_ENABLE_EFFECT_COMET != 0) && (RGBLED_ENABLE_EFFECT_COMET != 1)
#error "RGBLED_ENABLE_EFFECT_COMET must be 0 or 1"
#endif

#if (RGBLED_ENABLE_EFFECT_TWINKLE != 0) && (RGBLED_ENABLE_EFFECT_TWINKLE != 1)
#error "RGBLED_ENABLE_EFFECT_TWINKLE must be 0 or 1"
#endif

#if (RGBLED_ENABLE_EFFECT_TWINKLE_FADE != 0) && (RGBLED_ENABLE_EFFECT_TWINKLE_FADE != 1)
#error "RGBLED_ENABLE_EFFECT_TWINKLE_FADE must be 0 or 1"
#endif

#if (RGBLED_ENABLE_EFFECT_BLINK != 0) && (RGBLED_ENABLE_EFFECT_BLINK != 1)
#error "RGBLED_ENABLE_EFFECT_BLINK must be 0 or 1"
#endif

#if (RGBLED_ENABLE_EFFECT_STROBE != 0) && (RGBLED_ENABLE_EFFECT_STROBE != 1)
#error "RGBLED_ENABLE_EFFECT_STROBE must be 0 or 1"
#endif

#if (RGBLED_ENABLE_EFFECT_RUNNING != 0) && (RGBLED_ENABLE_EFFECT_RUNNING != 1)
#error "RGBLED_ENABLE_EFFECT_RUNNING must be 0 or 1"
#endif

#if (RGBLED_ENABLE_EFFECT_GRADIENT != 0) && (RGBLED_ENABLE_EFFECT_GRADIENT != 1)
#error "RGBLED_ENABLE_EFFECT_GRADIENT must be 0 or 1"
#endif

#if (RGBLED_ENABLE_EFFECT_FADE != 0) && (RGBLED_ENABLE_EFFECT_FADE != 1)
#error "RGBLED_ENABLE_EFFECT_FADE must be 0 or 1"
#endif

#if (RGBLED_ENABLE_EFFECT_FIRE != 0) && (RGBLED_ENABLE_EFFECT_FIRE != 1)
#error "RGBLED_ENABLE_EFFECT_FIRE must be 0 or 1"
#endif

#if (RGBLED_ENABLE_EFFECT_RAINBOW_CHASE != 0) && (RGBLED_ENABLE_EFFECT_RAINBOW_CHASE != 1)
#error "RGBLED_ENABLE_EFFECT_RAINBOW_CHASE must be 0 or 1"
#endif

#if (RGBLED_ENABLE_CTRL != 0) && (RGBLED_ENABLE_CTRL != 1)
#error "RGBLED_ENABLE_CTRL must be 0 or 1"
#endif

#endif /* RGBLED_CONF_H */