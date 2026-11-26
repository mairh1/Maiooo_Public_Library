# BUTTON 单按键事件库（v1.0.0）

定时器驱动的单按键手势识别中间件，支持**单击 / 双击 / 长按**三种事件。纯 C99，**零平台依赖**：电平与毫秒时间戳由调用者周期性喂入，库内不含任何硬件访问、OS API、动态内存与静态全局状态，天然支持多实例，可在 SysTick 等中断上下文直接调用。

## 文件组成

| 文件 | 说明 |
| --- | --- |
| `button.h` | 公共 API：类型定义、实例结构体、`BUTTON_CONFIG_DEFAULT` 便利宏 |
| `button.c` | 核心实现：时间戳消抖、手势状态机 |
| `button_conf.h` | 全部配置宏：功能裁剪开关与默认时间参数，可 `-D` 覆盖 |

## 设计要点

- **配置与实例分离**：回调 / 上下文 / 时间参数集中到 `button_config_t`，由用户定义为 `const` 对象编译进 ROM；运行实例 `button_t` 仅保存配置指针与状态，32 位平台 `sizeof(button_t) == 16` 字节。
- **时间戳消抖（非计数）**：原始电平跳变即重启消抖计时，连续稳定满阈值才确认边沿；按下 / 释放分别使用各自的消抖时间。不依赖固定采样周期，采样间隔变化不影响消抖时长。
- **双锚点分离**：消抖锚点 `deb_ts` 与手势锚点 `ts` 独立。按住中的释放毛刺只重启消抖计时，不会污染长按 / 点击计时；释放中的毛刺不会延长双击窗口。
- **回绕安全**：全部时间判定采用 `(uint32_t)(now - anchor) >= 阈值` 的无符号差值比较，毫秒时基在 `UINT32_MAX` 附近回绕不影响识别。
- **卡顿 / 低功耗恢复友好**：采样间隔变大时按真实时间差一拍推进——按住超时立即补报长按、窗口超时立即补报单击，不逐周期补帧。
- **上电保护**：初始化后假定按键按住，须先等到一次消抖确认的释放才开始识别，避免上电按住误触发。
- **长按一次性由状态编码**：进入 `LONG_HOLD` 状态即表示"已上报"，无需额外标志位，本次按住释放不产生任何点击。
- **同步尾回调**：事件在 `button_process()` 内同步回调，先更新状态、回调永远是分支最后一步，每次调用至多触发一次回调；无事件队列，适合裸机。
- **可裁剪特性**：双击 / 长按两个特性可通过 `button_conf.h` 编译期整体剔除，不用则零代码空间；两开关全关即纯单击库。

## 事件语义与默认时序

| 事件 | 触发时机 |
| --- | --- |
| `BUTTON_EVT_SINGLE_CLICK` | 有效点击释放后，双击窗口（默认 400ms）超时上报；关闭双击时释放即报 |
| `BUTTON_EVT_DOUBLE_CLICK` | 双击窗口内第二次有效点击释放时**立即**上报，不再上报单击 |
| `BUTTON_EVT_LONG_PRESS` | 按住达到阈值（默认 1000ms）**立即**上报一次，本次按住不再产生点击 |

默认时间参数（`button_conf.h`，均可 `-D` 覆盖或在配置结构中自定义）：

| 参数 | 默认值 | 说明 |
| --- | --- | --- |
| 采样周期 | 5ms（调用者保证） | 须远小于最短判定窗口 |
| `debounce_press_ms` | 20ms | 按下消抖，0 = 不消抖 |
| `debounce_release_ms` | 20ms | 释放消抖，0 = 不消抖 |
| `click_min_ms` / `click_max_ms` | 20ms / 300ms | 有效点击持续时间区间 |
| `double_gap_ms` | 400ms | 双击窗口，自第一次有效点击释放起算 |
| `long_press_ms` | 1000ms | 长按阈值，须大于 `click_max_ms` |

边界行为：

- **点击时长口径**：从消抖确认按下量到消抖确认释放，默认参数下物理按压约需 ≥40ms 才算有效点击。
- **第二次按住超限**：双击窗口内第二次按住超过 `click_max_ms` 时，当拍先结算第一次单击，随后降级继续跟踪本次按住——继续按住达到长按阈值仍会正常上报长按。
- **第二次点击太短**：第二次按压时长小于 `click_min_ms` 时结算第一次单击，不上报双击。
- **长按吞掉点击**：长按上报后本次按住释放不产生点击；时长越界（过短 / 过长但未达长按阈值）的按压释放无事件。
- **毛刺**：短于消抖时间的电平抖动被滤除；短于采样周期的毛刺无法被采到，属采样固有局限。

## 快速上手

```c
#include "button.h"

/* 1. 事件回调：在 button_process 调用者上下文同步执行，只置标志 / 写事件槽 */
static void
on_button(button_t * btn, button_event_t event, void * user_data)
{
    (void)btn;
    (void)user_data;
    switch (event)
    {
        case BUTTON_EVT_SINGLE_CLICK:
            /* 记录单击事件，主循环消费 */
            break;
        case BUTTON_EVT_DOUBLE_CLICK:
            break;
        case BUTTON_EVT_LONG_PRESS:
            break;
        default:
            break;
    }
}

/* 2. const 配置（ROM），时间参数取 conf 默认值 */
static const button_config_t s_cfg = BUTTON_CONFIG_DEFAULT(on_button, NULL);

/* 3. 实例（静态天然清零）与初始化 */
static button_t s_btn;

void
app_button_init(void)
{
    (void)button_init(&s_btn, &s_cfg);
}

/* 4. SysTick 钩子中每 5ms 喂入一次（active-low 按键：低电平 = 按下） */
void
app_button_tick(uint32_t now_ms)
{
    (void)button_process(&s_btn, (Bsp_ButtonRead() == 0u), now_ms);
}
```

自定义时间参数时直接填写结构体字段：

```c
static const button_config_t s_cfg = {
    .callback            = on_button,
    .user_data           = NULL,
    .debounce_press_ms   = 15u,
    .debounce_release_ms = 15u,
    .click_min_ms        = 30u,
    .click_max_ms        = 400u,
    .double_gap_ms       = 350u,
    .long_press_ms       = 1500u
};
```

## 配置裁剪矩阵

| 宏 | 默认 | 置 0 后剔除的内容 |
| --- | --- | --- |
| `BUTTON_CFG_USE_DOUBLE_CLICK` | 1 | `BUTTON_EVT_DOUBLE_CLICK` 枚举值、`double_gap_ms` 字段、双击等待状态与代码；行为退化为有效点击释放立即上报单击 |
| `BUTTON_CFG_USE_LONG_PRESS` | 1 | `BUTTON_EVT_LONG_PRESS` 枚举值、`long_press_ms` 字段、长按判定状态与代码；超长按住释放仅判为无效点击 |

时间参数宏（`BUTTON_CFG_DEBOUNCE_PRESS_MS` / `_RELEASE_MS`、`BUTTON_CFG_CLICK_MIN_MS` / `_MAX_MS`、`BUTTON_CFG_DOUBLE_GAP_MS`、`BUTTON_CFG_LONG_PRESS_MS`）仅作为 `BUTTON_CONFIG_DEFAULT` 的默认值来源，实际生效值以配置结构字段为准。

所有宏均带 `#ifndef` 默认值，可在 `button_conf.h` 中修改或用编译器 `-D` 覆盖（如 `-DBUTTON_CFG_USE_LONG_PRESS=0`）；开关非法取值在编译期 `#error` 报错，误用被裁剪的枚举值 / 字段在编译期报错。

> **注意**：开关只接受数值 `0` 或 `1`。不要写成 `true` / `false`——在严格 `-std=c99` 下 `true` 会被预处理为 `0`，导致功能被静默关闭。

## RAM / ROM 预算

`sizeof(button_t)`：32 位平台 **16 字节**（配置指针 4B + 两个时间戳 8B + 状态 / 电平 3B + 对齐填充 1B）；64 位平台 24 字节。配置结构（约 16~20B）全部位于 ROM，多实例可共享。

Flash 实测（riscv32-wch-elf-gcc 15.2.0，rv32imac/ilp32，`-Os`，仅 `button.c` 的 `.text`）：

| 配置 | `.text` | 说明 |
| --- | --- | --- |
| 双开关全开 | 408 B | 单击 + 双击 + 长按 |
| 仅双击 | 376 B | 裁剪长按 |
| 仅长按 | 296 B | 裁剪双击 |
| 全裁剪 | 236 B | 纯单击库 |

## 与 lwbtn 手动模式的口径对照（迁移参考）

本库的事件模型对齐 lwbtn 手动模式（`lwbtn_set_btn_state` + `lwbtn_process_ex`）的常见用法，供替换时参考：

| lwbtn | button | 说明 |
| --- | --- | --- |
| `lwbtn_init_ex(group, btn, 1, NULL, cb)` | `button_init(&btn, &cfg)` | 单按键无需 group；回调与时间参数移入 const 配置 |
| `lwbtn_set_btn_state` + `lwbtn_process_ex(group, now)` | `button_process(&btn, pressed, now)` | 合并为单入口，消抖内置 |
| `LWBTN_EVT_ONCLICK` + `lwbtn_click_get_count` 判 1 / 2 | `BUTTON_EVT_SINGLE_CLICK` / `BUTTON_EVT_DOUBLE_CLICK` | 连击次数翻译由库完成 |
| 应用层自判长按（`lwbtn_is_btn_active` + 时间戳） | `BUTTON_EVT_LONG_PRESS` | 长按判定内置，按住达阈值一次性上报 |
| `LWBTN_EVT_ONPRESS` / `ONRELEASE` | 不提供 | 本库只输出三种手势事件 |
| `lwbtn_opts.h` 编译期配置 | `button_conf.h` + 配置结构 | 时间参数改为运行期 const 配置，多实例可各异 |

## 集成方法

将 `button.h`、`button.c`、`button_conf.h` 三个文件加入工程（或仅添加 include 路径并把 `button.c` 加入编译），无其它依赖。需要裁剪特性时改 `button_conf.h` 或加 `-D`，不要改 `button.c`。

## 设计约束与注意事项

- **回调须短小**：回调在 `button_process()` 内同步执行（可能处于中断上下文），只宜置标志 / 写事件槽，不得阻塞、打印或调用耗时外设操作；回调内不得重新初始化同一实例。
- **单上下文喂入**：模块不关中断、不加锁；同一实例只允许在一个上下文（如 SysTick 钩子）喂入，并发互斥由调用方保证。不同实例之间互不影响。
- **实例初始化**：首次调用 `button_init()` 前须将实例清零（静态实例天然清零；自动变量使用 `button_t btn = {0}`）。重新 `button_init()` 即复位（上电保护重走）。
- **配置生命周期**：`button_config_t` 须在实例整个生命周期内保持有效，推荐 `static const`。
- **参数校验**：`click_min_ms` / `click_max_ms` 须非 0 且 min ≤ max；双击窗口、长按阈值须非 0；双开关同开时 `long_press_ms` 须大于 `click_max_ms`（保证第二次按住超限时"先结算单击、再降级判长按"的确定顺序）。违反返回 `BUTTON_ERR_INVALID_CONFIG`。消抖时间允许 0（不消抖）。
- **多实例共享配置**：多个实例可指向同一份配置（此时 `user_data` 相同）；需要不同上下文的实例请各自定义配置对象。

## 许可证

WTFPL，与仓库整体一致。