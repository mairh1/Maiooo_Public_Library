# Driver-Port 硬件解耦模式详解

## 1. 传统驱动编写的通病

很多初中级嵌入式工程师习惯这样写驱动：
```c
/* oled.c - 深度绑定硬件的错误示范 */
#include "stm32f10x.h"

void OLED_WriteByte(uint8_t data)
{
    /* 直接写死操作 GPIOB 的 Pin 8 和 Pin 9 */
    GPIO_ResetBits(GPIOB, GPIO_Pin_8);
    // ...
}
```
**这种写法带来的灾难**：
1. 如果另一块板子上 OLED 接在 GPIOA 上，必须重改甚至重写驱动代码。
2. 同一个工程里挂两块 OLED 时，无法复用同一套函数。
3. 换成 GD32 或 CH32 芯片时，整个驱动报废重修。

---

## 2. 外部器件协议与板级组装

协议核心定义它需要的事务，BSP 以实例上下文绑定板级资源。固定接口和操作表均可实现这一边界。下例演示同步 SPI OLED，当一次操作只需一个 D/C 阶段时，用单个调用持有完整传输。项目若集中维护 `Drv_Status_t`，可将其定义放在驱动共享头中，定义示例见[同步发送模板](../templates/driver_template.h)。

```c
/* driver/oled/oled.h 中的接口片段 */
typedef struct
{
    Drv_Status_t (*write_sync)(void *ctx, bool data_phase, const uint8_t *data, size_t length);
    Drv_Status_t (*reset)(void *ctx);
} Oled_Port_Ops_t;

typedef struct
{
    const Oled_Port_Ops_t *ops;
    void *port_ctx;
    uint8_t width;
    uint8_t height;
    bool is_initialized;
} Oled_Driver_t;

Drv_Status_t Oled_Init(Oled_Driver_t *dev, const Oled_Port_Ops_t *ops, void *port_ctx);
Drv_Status_t Oled_Clear(Oled_Driver_t *dev);
Drv_Status_t Oled_ShowChar(Oled_Driver_t *dev, uint8_t x, uint8_t y, char chr);
```

`write_sync` 由普通上下文调用。板级实现取得共享总线所有权，配置该实例的 SPI 参数与 D/C，在同一事务内处理 CS 和数据，完成后释放总线。失败时按控制器规则停止或隔离传输、恢复片选状态，再交接总线。调用返回后允许复用缓冲区，实现须保证 DMA 等已不再访问它。若协议要求多个阶段共用一次片选，将它们作为同一事务建模。I²C 地址写入后需要 repeated START 的寄存器读同理。补全返回码、等待上界及复位条件后再用于目标项目。

```c
/* bsp/bsp_oled.c 的组装片段。板级上下文与同签名钩子由 BSP 定义。 */
static const Oled_Port_Ops_t s_oled_ops =
{
    .write_sync = Bsp_Oled_WriteSync,
    .reset = Bsp_Oled_Reset,
};

static Oled_Driver_t s_main_screen;

Drv_Status_t Bsp_Oled_Init(void)
{
    return Oled_Init(&s_main_screen, &s_oled_ops, &g_main_screen_ctx);
}
```

## 3. 选择依据

- 多个 OLED 句柄分别持有器件状态和上下文。共享同一控制器时，各实例经同一总线服务仲裁。
- 固定函数适合单一实现。两个实例分别使用硬件 SPI 和模拟 SPI 时，可注入不同操作表，或由统一的固定函数根据上下文分派。详见[组装与资源边界](architecture-boundaries.md)。
- 新平台维持协议、事务时序和生命周期语义时，优先复用核心。能力不匹配时调整契约或核心，并重测相关事务。主机 stub 可以测试命令序列、错误传播和绘图算法，板级时序须在目标验证。
