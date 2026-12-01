# RGB_Driver

独立的低内存 RGB 可寻址灯阵列驱动（WS2812 等）。设计思想参考 NeoPixel 的像素模型、FastLED 的整数颜色运算和 WS2812FX 的时间驱动特效，但本库不兼容、不依赖、也不复制上述项目。

**v1.2.0**：内置 17 个灯带特效，按特效逐项编译期裁剪；新增"无协议层"通讯控制模块，支持经蓝牙 / 串口 / USB 远程切换灯效。

## 特点

- 纯 C99，核心零平台依赖；不包含 MCU、GPIO、SPI、DMA 或 RTOS 头文件。
- 不使用 `malloc`、浮点数或隐藏全局像素缓冲区；库零静态可变状态。
- 像素缓冲区由调用者提供，每颗 RGB 灯占 3 字节。
- RGB/GRB 通道顺序由 `rgbled_conf.h` 配置。
- 发送协议由 `rgbled_io_t` 回调实现，可接 GPIO、SPI、DMA、定时器或其他外设。
- `rgbled_update()` 与 `rgbled_show()` 分离：特效只改像素，发送由应用显式触发。
- **17 个内置特效**，每个一个裁剪宏，默认仅开 3 个参考特效，按需开启。
- **特效固定 ID 注册表**：裁剪某特效不会使其余 ID 移位，便于通讯协议引用。
- **通讯命令分发**（`rgbled_ctrl`）：应用解析 BLE/UART/USB 帧后一行调用切换灯效，返回码即 ACK。
- 可通过回调扩展特效，不要求为特效分配动态内存。

## 分层架构

```
+----------------------------------------------+
|  应用层（你的代码）                           |
|  BLE / UART / USB 接收 → 自行解析帧           |
+----------------------------------------------+
        |  rgbled_cmd_t（线程上下文）
        |  rgbled_ctrl_exec() → 返回码即 ACK
+----------------------------------------------+
|  通讯控制    rgbled_ctrl.c（可选，无协议层）  |
|  内置特效    rgbled_effects.c（17 个 + ID 表）|
|  驱动核心    rgbled.c                         |
|  编译期配置  rgbled_conf.h                    |
+----------------------------------------------+
        |  输出契约（rgbled_io.h）：rgbled_io_t 回调集合
        |  write/latch/lock/unlock + io_ctx 透传
+----------------------------------------------+
|  平台适配层（你实现回调）                      |
|  GPIO 位崩 / SPI+DMA / 定时器 / RMT           |
+----------------------------------------------+
        |
+----------------------------------------------+
|  WS2812 等可寻址 RGB 灯带硬件                  |
+----------------------------------------------+
```

核心层不含任何 MCU 头文件；碰硬件的动作收敛在 `rgbled_io_t` 四个回调里，换平台只替换回调实现。通讯层同理：传输与帧格式由应用负责，库只做命令分发与参数映射。

## 文件

| 文件 | 作用 |
|---|---|
| `rgbled.h` | 公共类型和核心 API（自动包含下面两个头） |
| `rgbled.c` | 平台无关核心（像素/亮度/发送/特效调度） |
| `rgbled_effects.h` | 特效参数结构体、特效 ID、扩展特效声明 |
| `rgbled_effects.c` | 17 个内置特效实现 + ID 注册表 |
| `rgbled_ctrl.h` / `rgbled_ctrl.c` | 通讯命令分发模块（`RGBLED_ENABLE_CTRL=1` 时编译） |
| `rgbled_io.h` | 底层发送回调契约 |
| `rgbled_conf.h` | 编译期配置（含逐特效裁剪宏） |
| `test/test_rgbled.c` | 宿主机逻辑测试（mock io + 断言，不参与固件编译） |
| `Makefile` | 宿主机测试构建（`make test` / `make test-all`） |

## 最小接入

```c
#include "rgbled.h"

static rgbled_color_t pixels[16];
static rgbled_io_t io = {
    .write = board_rgb_write,
    .latch = board_rgb_latch,
    .lock = NULL,
    .unlock = NULL,
};
static rgbled_dev_t led;

rgbled_init(&led, pixels, 16, &io, board_context);
rgbled_fill(&led, rgbled_color(8, 0, 20));
rgbled_set_brightness(&led, 180);
rgbled_show(&led);
```

`write` 每次接收一个灯的 3 个通道字节。默认顺序为 GRB，底层回调只负责按目标硬件时序发送这 3 个字节；复位/锁存由 `latch` 完成。

## 内置特效（17 个）

特效函数签名统一为：

```c
rgbled_result_t effect(rgbled_dev_t *dev, uint32_t now_ms,
                       uint32_t elapsed_ms, void *effect_ctx);
```

每个特效定义自己的参数结构体作为 `effect_ctx`。速度统一毫秒（`uint16_t`），字段值 `0` 表示用内置默认值。**特效 ID 为固定枚举值**（`rgbled_effect_id_t`），裁剪不移位。

| ID | 特效 | 裁剪宏后缀 | 默认 | 状态 | HSV | 参数 / ctx |
|---|---|---|---|---|---|---|
| 0 | static 静态 | `STATIC` | 1 | 无 | 无 | `rgbled_color_t*`（必选） |
| 1 | breathe 呼吸 | `BREATHE` | 1 | 无 | 无 | legacy：`rgbled_color_t*`（固定 2s）；`_ex`：`rgbled_breathe_params_t*` 或 NULL |
| 2 | rainbow 流动彩虹 | `RAINBOW` | 1 | 无 | 是 | NULL 或 `rgbled_rainbow_params_t*` |
| 3 | wipe 流水填充 | `WIPE` | 0 | 无 | 无 | NULL 或 `rgbled_wipe_params_t*` |
| 4 | chase 色块追逐 | `CHASE` | 0 | 无 | 无 | NULL 或 `rgbled_chase_params_t*` |
| 5 | theater 跑马灯 | `THEATER` | 0 | 无 | 无 | NULL 或 `rgbled_theater_params_t*` |
| 6 | scanner 来回扫描 | `SCANNER` | 0 | 有 | 无 | `rgbled_scanner_params_t*`（含 work） |
| 7 | comet 彗星拖尾 | `COMET` | 0 | 有 | 无 | `rgbled_comet_params_t*`（comets>1 即多彗星） |
| 8 | twinkle 随机星闪 | `TWINKLE` | 0 | 有 | 无 | `rgbled_twinkle_params_t*` |
| 9 | twinkle_fade 彩星渐变 | `TWINKLE_FADE` | 0 | 有 | 无 | `rgbled_twinkle_fade_params_t*` |
| 10 | blink 双色闪变 | `BLINK` | 0 | 无 | 无 | NULL 或 `rgbled_blink_params_t*` |
| 11 | strobe 爆闪 | `STROBE` | 0 | 无 | 无 | NULL 或 `rgbled_strobe_params_t*` |
| 12 | running 正弦波浪 | `RUNNING` | 0 | 无 | 无 | NULL 或 `rgbled_running_params_t*` |
| 13 | gradient 双色渐变 | `GRADIENT` | 0 | 无 | 无 | NULL 或 `rgbled_gradient_params_t*` |
| 14 | fade 交叉渐变 | `FADE` | 0 | 无 | 无 | NULL 或 `rgbled_fade_params_t*` |
| 15 | fire 火焰 | `FIRE` | 0 | 有 | 无 | `rgbled_fire_params_t*` |
| 16 | rainbow_chase 彩虹跑马 | `RAINBOW_CHASE` | 0 | 无 | 是 | NULL 或 `rgbled_rainbow_chase_params_t*` |
| 255 | CUSTOM | — | — | — | — | 用户回调 / 未知（仅状态上报） |

裁剪宏全名 `RGBLED_ENABLE_EFFECT_<后缀>`，均受总开关 `RGBLED_ENABLE_EFFECTS` 约束。

### 无状态 vs 有状态

- **无状态特效**：由 `now_ms` 取模驱动，回绕安全；`ctx=NULL` 用默认参数。
- **有状态特效**（scanner/comet/twinkle/twinkle_fade/fire）：由 `elapsed_ms` 累积步进（帧率无关），状态与 `work` 缓冲都在调用方 `ctx` 内。`params` 整体零初始化（`= {0}`），`params.work` 指向调用方提供的 **>= count 字节** 缓冲；首帧自动清零 work 并播种。`ctx` 或 `work` 为 NULL 返回 `RGBLED_ERR_PARAM`。

### 用法示例

```c
/* 本地回调注册（方案 A，底层主 API） */
rgbled_set_effect(&led, rgbled_effect_rainbow, NULL);

/* 有状态特效：调用方提供 work 缓冲 */
static uint8_t work[16];
static rgbled_comet_params_t comet = {0};
comet.color = rgbled_color(0, 0, 255);
comet.comets = 3;
comet.work = work;
rgbled_set_effect(&led, rgbled_effect_comet, &comet);

/* 按固定 ID 切换（本地便捷入口） */
rgbled_set_effect_id(&led, RGBLED_EFFECT_THEATER, NULL);

/* 主循环 */
for (;;) {
    rgbled_update(&led, board_millis());
    rgbled_show(&led);
}
```

> 呼吸特效有两个入口：`rgbled_effect_breathe`（legacy，接收色指针，固定 2s，行为与 1.1.0 一致）与 `rgbled_effect_breathe_ex`（接收 `rgbled_breathe_params_t*` 或 NULL，可调周期）。二者并存以保证旧代码零破坏。ID 注册表的 BREATHE 指向 `_ex`。

## 通讯控制（蓝牙 / 串口 / USB）

`RGBLED_ENABLE_CTRL=1` 时编译 `rgbled_ctrl` 模块。**库不做帧解析**：应用按自己的传输协议解析 BLE/UART/USB 数据，填充 `rgbled_cmd_t`，调用 `rgbled_ctrl_exec()`。返回码即 ACK 结果，由应用打包响应帧回传。库不持有 tx 回调、不触发 `show`（刷新仍归应用主循环）。

命令集（`rgbled_cmd_id_t`）：

| 命令 | 取用字段 | 动作 |
|---|---|---|
| `RGBLED_CMD_SET_EFFECT` | `effect_id, color1, color2, speed_ms, extra` | 切换特效 |
| `RGBLED_CMD_SET_BRIGHTNESS` | `brightness` | 设置全局亮度 |
| `RGBLED_CMD_SET_COLOR` | `color1` | 静态填充颜色（特效运行中会被下一帧覆盖，需先发 `STOP`） |
| `RGBLED_CMD_STOP` | — | 停止并解绑特效 |
| `RGBLED_CMD_GET_STATUS` | 输出 `rgbled_status_t` | 查询当前 ID/亮度/灯数/运行标志 |

通用参数映射：`color1`→主色，`color2`→副色，`speed_ms`→step/period/shift/on_ms（0=默认），`extra` 按特效取用（chase→size，scanner→decay，comet→comets，twinkle/twinkle_fade→density，running→width，fire→sparking）。有状态特效的 `work` 缓冲在 `rgbled_ctrl_init()` 时提供，切换时自动挂接并复位状态；work 不足返回 `RGBLED_ERR_PARAM`，被裁剪 ID 返回 `RGBLED_ERR_NOT_SUPPORTED`。`strobe` 的 `off_ms` 不由命令配置，固定使用特效默认 950ms。

```c
static rgbled_ctrl_t ctrl;
static uint8_t work[16];

rgbled_ctrl_init(&ctrl, &led, work, sizeof(work));

/* 应用解析完一帧后（线程上下文，勿在 ISR 中调用）： */
rgbled_cmd_t cmd = {0};
cmd.cmd       = RGBLED_CMD_SET_EFFECT;
cmd.effect_id = RGBLED_EFFECT_COMET;
cmd.color1    = rgbled_color(0, 0, 255);
cmd.speed_ms  = 30;
cmd.extra     = 3;                 /* 3 颗彗星 */
rgbled_result_t ack = rgbled_ctrl_exec(&ctrl, &cmd, NULL);
board_send_ack(ack);               /* 应用按自己的响应帧格式回传 */

/* 查询状态 */
rgbled_status_t st;
cmd.cmd = RGBLED_CMD_GET_STATUS;
rgbled_ctrl_exec(&ctrl, &cmd, &st);
```

接入要点：
- **ISR 安全**：UART/BLE/USB 接收中断里先把字节存入环形缓冲，主循环再解析并调用 `exec`。全部 API 仅限线程上下文。
- **多实例**：多个 `rgbled_ctrl_t` 各绑一个 `dev`，应用按设备地址路由（库不做寻址）。
- **外部回调检测**：若应用绕过 ctrl 直接 `rgbled_set_effect()` 注册自定义回调，`GET_STATUS` 的 `effect_id` 上报 `RGBLED_EFFECT_CUSTOM`。

## 配置

`rgbled_conf.h`，所有宏可用 `-D` 覆盖：

- `RGBLED_COLOR_ORDER`：`RGBLED_ORDER_RGB` 或 `RGBLED_ORDER_GRB`（默认 GRB）。
- `RGBLED_ENABLE_HSV`：HSV 转 RGB 工具及彩虹类特效（默认 1）。
- `RGBLED_ENABLE_EFFECTS`：特效总开关（默认 1）；置 0 裁剪全部特效与 ctrl。
- `RGBLED_ENABLE_EFFECT_<NAME>`：逐特效开关，默认仅 STATIC/BREATHE/RAINBOW=1，其余 14 个=0。
- `RGBLED_ENABLE_CTRL`：通讯命令分发模块（默认 0）。
- `RGBLED_LATCH_US`：默认锁存时间 µs（默认 80）。

依赖规则：`RGBLED_ENABLE_HSV=0` 时 RAINBOW / RAINBOW_CHASE 一并裁剪（无论其自身宏）。非法宏值（非 0/1）触发 `#error`。

全特效 + 通讯开启示例（编译命令行）：

```
-DRGBLED_ENABLE_CTRL=1
-DRGBLED_ENABLE_EFFECT_WIPE=1 -DRGBLED_ENABLE_EFFECT_CHASE=1
-DRGBLED_ENABLE_EFFECT_THEATER=1 -DRGBLED_ENABLE_EFFECT_SCANNER=1
-DRGBLED_ENABLE_EFFECT_COMET=1 -DRGBLED_ENABLE_EFFECT_TWINKLE=1
-DRGBLED_ENABLE_EFFECT_TWINKLE_FADE=1 -DRGBLED_ENABLE_EFFECT_BLINK=1
-DRGBLED_ENABLE_EFFECT_STROBE=1 -DRGBLED_ENABLE_EFFECT_RUNNING=1
-DRGBLED_ENABLE_EFFECT_GRADIENT=1 -DRGBLED_ENABLE_EFFECT_FADE=1
-DRGBLED_ENABLE_EFFECT_FIRE=1 -DRGBLED_ENABLE_EFFECT_RAINBOW_CHASE=1
```

## API 参考

单位约定：颜色与 HSV 各分量 0~255 `uint8_t`（h=255 对应 360°）；`now_ms`/`elapsed_ms` 毫秒，`RGBLED_LATCH_US` 微秒。除特别注明外返回 `rgbled_result_t`。

| 函数 | 说明 |
|---|---|
| `rgbled_init` | 清零缓冲并绑定回调（write 必选） |
| `rgbled_deinit` | 清初始化标志、停止特效、复位最近 io 错误，不动缓冲内容与硬件 |
| `rgbled_set_pixel` / `rgbled_get_pixel` | 写/读单颗灯缓冲 |
| `rgbled_fill` / `rgbled_clear` | 全填同色 / 全黑 |
| `rgbled_set_brightness` / `rgbled_get_brightness` | 全局亮度（show 时才应用） |
| `rgbled_show` | 逐灯缩放发送 3 字节 + latch；失败先解锁再返回 `RGBLED_ERR_IO` |
| `rgbled_get_last_io_error` | 最近一次底层回调原始返回码 |
| `rgbled_set_effect` / `rgbled_stop_effect` / `rgbled_update` | 特效注册/停止/推进一帧 |
| `rgbled_set_effect_id` | 按固定 ID 注册特效；裁剪 ID 返回 `NOT_SUPPORTED` |
| `rgbled_effect_find` | 按 ID 查回调，裁剪/非法返回 NULL |
| `rgbled_color` / `rgbled_color_scale` / `rgbled_color_mix` | 颜色构造/缩放/混合 |
| `rgbled_color_from_hsv` | 整数 HSV→RGB（需 `RGBLED_ENABLE_HSV=1`） |
| `rgbled_ctrl_init` / `rgbled_ctrl_deinit` / `rgbled_ctrl_exec` | 通讯控制实例绑定/复位/命令分发（需 `RGBLED_ENABLE_CTRL=1`） |

## 内存估算

- 像素区：`3 × count` 字节（60 灯 = 180 字节）。
- `rgbled_dev_t`：指针/计数/状态/回调，无第二份像素数组。
- 有状态特效：调用方额外提供 `count` 字节 work 缓冲（每灯 1 字节）。
- `rgbled_ctrl_t`：含一个 params 联合体（容纳最大特效参数，约数十字节）+ 绑定信息，由调用方分配。
- 库本身零静态可变状态；正弦表/注册表为 const，仅占 flash。

## 测试

`test/test_rgbled.c` 为纯 C99 宿主机测试（mock io + 断言），覆盖核心 API、各特效多帧推进、count=1/计时器回绕/work 边界、ID 注册表与裁剪拒绝、ctrl 五命令与参数映射。各测试用对应 conf 宏包裹，可在任意裁剪配置下编译。

```
make test          # 默认裁剪配置（STATIC/BREATHE/RAINBOW，CTRL 关闭）
make test-all      # 全特效 + CTRL

# 或手工编译：
gcc -std=c99 -Wall -Wextra -I. test/test_rgbled.c rgbled.c rgbled_effects.c rgbled_ctrl.c -o test_rgbled
# 全特效 + ctrl 追加上一节的 -D 宏
```

## 移植原则

核心不判断具体 MCU，也不实现 GPIO/SPI 时序。应用只需提供 `write`（发送已排序的 RGB 三字节）、`latch`（复位/锁存等待）、可选 `lock`/`unlock`（多线程保护整帧）。位时序参数见归档 [WS2812B.pdf](WS2812B.pdf)（800Kbps NZR 协议）。

## 结果码

| 结果码 | 语义 |
|---|---|
| `RGBLED_OK` | 成功 |
| `RGBLED_ERR_PARAM` | 参数非法（空指针、越界、work 不足、非法命令） |
| `RGBLED_ERR_NOT_READY` | 设备/控制实例未初始化 |
| `RGBLED_ERR_IO` | 底层发送失败 |
| `RGBLED_ERR_STATE` | 当前状态不允许（如未设特效就 update） |
| `RGBLED_ERR_NOT_SUPPORTED` | 功能被 conf 裁剪或 ID 非法 |

## 线程安全

- 不同 `rgbled_dev_t` / `rgbled_ctrl_t` 实例之间并发安全。
- 同一实例的 API 非线程安全，多线程访问需外部互斥；共享物理发送通道时用 `lock`/`unlock` 保护整帧。
- `lock` 与 `unlock` 必须成对提供，只填其一时 `rgbled_init()` 返回 `RGBLED_ERR_PARAM`（避免只加锁不解锁的死锁）。
- `init`/`deinit` 与运行期调用不支持并发。
- 全部 API 仅限线程上下文，禁止在 ISR 中调用。

## 已知坑

- WS2812 复位 >50µs，部分兼容灯珠需 280µs 以上；`RGBLED_LATCH_US` 默认 80µs，不满足时 `-DRGBLED_LATCH_US=300`。
- `rgbled_init()` 会清零调用方像素缓冲；init 前预填的颜色需在 init 后重写。
- 整数 HSV 在 `s=0` 时次要通道可能比 `v` 低 1（定点近似固有损失）。
- **v1.2.0 行为变更**：`RGBLED_ENABLE_HSV=0` 时 rainbow/rainbow_chase 的声明与实现随裁剪消失（1.1.0 是编译但返回 `NOT_SUPPORTED`）。
- 呼吸特效 legacy 入口固定 2s；要调周期用 `rgbled_effect_breathe_ex`。
- 有状态特效的 work 缓冲须 >= count 字节且由调用方零初始化 params；库不校验 work 容量（ctrl 路径会校验）。
- 极长灯带（count > 32767）时 scanner 的 int16 位置运算可能溢出，常规灯带不受影响。

## 限制

- 当前版本只支持三通道 RGB，不处理 RGBW。
- 核心 API 不可在 ISR 中调用。
- `rgbled_show()` 逐灯调用 `write`；平台要求连续 DMA 时应在应用回调中聚合或自行编码。
- 通讯模块不含帧解析/持久化/多机寻址，这些由应用实现。