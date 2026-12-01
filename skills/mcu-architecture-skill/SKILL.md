---
name: mcu-architecture-design
description: 通用嵌入式单片机（MCU）固件架构设计规范与最佳实践指南。适用于 ARM Cortex-M、RISC-V 等平台的裸机系统开发，涵盖两轨工程布局、严格单向分层依赖、时间片+事件驱动混合调度、Driver-Port 硬件抽象模型、零阻塞防御式超时及中断安全设计。
---

# 通用 MCU 裸机固件架构设计指南

本规范提炼自高可靠性嵌入式工程实践，面向主流单片机裸机环境（STM32、GD32、CH32、NXP、ESP 等）。旨在解决裸机代码中常见的**“业务硬件强耦合”、“全局变量滥用”、“满屏阻塞延时”、“中断卡死整机”**等顽疾。

**适用范围与边界**：
- 适用：ARM Cortex-M、RISC-V 等 32 位裸机固件的架构设计与代码评审；
- 可用但有前提：8 位平台（AVR、8051 等）需按模板注释将 32 位共享变量读写降级为临界区实现；
- 不适用：RTOS 任务模型、Linux 驱动模型及依赖动态内存/虚拟内存的富系统。

---

## 1. 核心架构硬规则（Hard Rules）

1. **两轨隔离（Two-Track Layout）**：官方 SDK/外设库/启动文件归入 Vendor 轨，保持只读；自有代码全部放入 Project 轨，严禁混杂修改。
2. **单向分层依赖**：仅允许自顶向下单向包含，驱动层（Driver）绝对禁止包含板级头文件（BSP），中间件（Middleware）绝对禁止依赖硬件寄存器与驱动。
3. **零死等与超时传播（Fail-Closed Wait）**：所有等待硬件就绪、通信标志、时钟锁定的 `while` 循环**必须带有超时时限（Timeout/Deadline）**，并在超时发生时将错误码逐层向上抛出，严禁单片机死循环。
4. **中断极度克制（Lightweight ISR）**：ISR 严格遵循“快进快出”，只允许清标志、数据入环形队列、置位状态。绝对禁止在 ISR 中使用延时（`delay`）、等待阻塞或调用耗时复杂的函数。
5. **禁用动态内存分配**：除特异场景并单独审批外，禁止在裸机工程中使用 `malloc/calloc/free`，一律使用静态分配或对象池，彻底消除内存碎片和泄漏隐患。
6. **面向对象与实例封装**：驱动和组件统一采用结构体控制块（`Control Block`）管理状态，避免散落的全局状态变量，提升模块多实例复用能力。

---

## 2. 软件分层与两轨布局

### 2.1 目录组织结构

```text
<project-root>/
├── vendor/                   # 【Vendor 轨】厂商 SDK、外设库、启动文件（只读隔离）
│   ├── CMSIS/ / core/        # 内核支持（core_cm*.h / core_riscv.h）
│   ├── startup/              # 启动汇编（startup_*.s / .S）
│   └── peripheral/           # 芯片官方标准库或 HAL/LL 源文件
│
├── app/                      # 【Project 轨】应用业务层（每模块一独立目录）
│   ├── app_main.c/h          # 业务主逻辑
│   └── app_<module>/         # 独立业务模块（如 app_sensor, app_hmi）
│
├── bsp/                      # 【Project 轨】板级支持包（硬件接线组装）
│   ├── bsp_init.c/h          # 板级总初始化（时钟、引脚分配、外设挂载）
│   ├── bsp_pinmap.h          # 硬件引脚分配单一事实源（Pin Definition）
│   └── bsp_irq.c/h           # 中断优先级与分发管理
│
├── driver/                   # 【Project 轨】外设驱动层（Driver-Port 模式）
│   └── <name>/               # 每个外设一目录（如 driver/uart/、driver/spi_flash/）
│       ├── <name>.c/.h       # 通用设备操作逻辑
│       └── <name>_port.h     # 硬件适配抽象接口（外设基址、底层操作函数）
│
├── middleware/               # 【Project 轨】通用纯软件组件（完全脱离硬件）
│   ├── ringbuffer/           # 环形缓冲区
│   ├── scheduler/            # 协程/时间片任务调度器
│   ├── event_queue/          # 事件队列
│   └── protocol/             # 通信解析协议栈
│
├── config/                   # 【Project 轨】工程配置头文件（平台无关，至少包含以下两个）
│   ├── config_global.h       # 系统参数、全局宏定义、纯类型声明
│   └── config_version.h      # 固件版本信息描述
│
└── docs/                     # 设计文档与硬件契约（引脚、时钟、内存映射）
```

### 2.2 分层调用依赖约束

```text
       ┌───────────────┐
       │      app      │  (业务逻辑：状态机、功能流程)
       └───────┬───────┘
          ┌────┴───────────────┐
          ▼                    ▼
   ┌─────────────┐      ┌──────────────┐
   │     bsp     │      │  middleware  │  (通用软件组件：队列/调度器/解析器)
   └──────┬──────┘      └──────┬───────┘
          ▼                    ▼
   ┌─────────────┐      ┌──────────────┐
   │   driver    │      │ 纯软件实现    │  (不依赖驱动与芯片)
   └──────┬──────┘      └──────────────┘
          ▼
   ┌─────────────┐
   │ vendor SDK  │  (底层寄存器/芯片厂商库)
   └─────────────┘
```

- **App 层**：调用 BSP 完成板级动作，调用 Middleware 进行业务数据处理。
- **BSP 层**：作为“胶水层”，将具体板子的引脚配置（`bsp_pinmap.h`）绑定到底层的 `driver`。
- **Driver 层**：纯通用设备逻辑，不关心当前驱动绑定在哪个 GPIO 引脚上。
- **Middleware 层**：纯 C 语言逻辑，可在 PC 模拟器上直接运行单测。

---

## 3. 裸机运行调度架构：时间片轮询 + 事件队列

推荐采用**“时间片轮询”驱动周期任务 + “环形事件队列”解耦中断与突发事件**的混合架构：

```mermaid
flowchart TD
    ISR["硬件中断 (ISR)"] -->|只压入事件| EQ["事件队列 (Event Queue)"]
    TICK["SysTick (1ms 中断)"] -->|提供心跳| SCHED["时间片调度器 (Scheduler)"]

    subgraph MainLoop ["后台主循环 while(1)"]
        SCHED -->|时间片触发| T1["周期任务 1 (按键扫描 10ms)"]
        SCHED -->|时间片触发| T2["周期任务 2 (传感器采集 200ms)"]
        EQ -->|拉取事件分发| EVT_DISPATCH["事件分发器 (Task_EventDispatch)"]
        EVT_DISPATCH --> FSM["业务状态机 (FSM)"]
    end
```

### 3.1 任务设计法则
- **非阻塞原则**：每个任务必须在极短时间内（通常 < 1ms）返回，禁止任何长延时死等。
- **状态机化拆分**：多步骤流程（如传感器发送指令 -> 等待转换完成 -> 读取数据）拆为状态机，分片执行。

---

## 4. 驱动解耦模型：Driver-Port 模式

外设驱动模块必须实现“逻辑”与“硬件”的剥离：

```c
/* driver/uart/uart_port.h - 底层操作接口（由 BSP 实现并注入） */
typedef struct
{
    Drv_Status_t (*lowlevel_init)(void *inst);
    Drv_Status_t (*tx_byte)(void *inst, uint8_t ch, uint32_t timeout_ticks);
    Drv_Status_t (*rx_byte)(void *inst, uint8_t *ch, uint32_t timeout_ticks);
} Uart_Port_Ops_t;

/* driver/uart/uart.h - 驱动公开接口（控制块与操作集分离） */
typedef struct
{
    void                   *instance;   /**< 外设寄存器基地址指针 */
    const Uart_Port_Ops_t  *ops;        /**< 底层操作句柄 */
    bool                    is_inited;  /**< 初始化标志 */
} Uart_Driver_t;

Drv_Status_t Uart_Init(Uart_Driver_t *driver, void *instance, const Uart_Port_Ops_t *ops);
Drv_Status_t Uart_Send(Uart_Driver_t *driver, const uint8_t *data, uint16_t len, uint32_t timeout_ticks);
void         Uart_HandleIrq(Uart_Driver_t *driver);
```

统一约定：错误码统一使用 `Drv_Status_t`（`0` 成功、负值失败，定义在 `driver/driver_status.h`，模板中给出等价定义）；类型命名 `<模块>_t`，操作集命名 `<模块>_Port_Ops_t`，函数命名 `<模块>_<动词>`。

- 在 `bsp/` 中实现 `Uart_Port_Ops_t` 的各钩子（引脚、波特率、收发），填充 `Uart_Driver_t` 实例并调用 `Uart_Init`；
- 当更换 MCU 芯片时，**只需重写 Port/BSP 绑定，所有外设驱动和上层业务逻辑 100% 复用**。

---

## 5. 防御式编程（Fail-Closed）关键实践

### 5.1 硬件等待必须带超时
```c
/* 错误写法：死循环等待标志，硬件异常时整机卡死 */
while (!(USART1->SR & USART_FLAG_TC));

/* 正确写法：基于时间差判断，天然兼容 32 位 Tick 回绕 */
uint32_t start_tick = Scheduler_GetTick();
while (!(USART1->SR & USART_FLAG_TC))
{
    if ((Scheduler_GetTick() - start_tick) >= TIMEOUT_MS)
    {
        return DRV_ERR_TIMEOUT; /* 超时退出，由上层重试或降级告警 */
    }
}
```

### 5.2 中断前后台安全交换
- 中断与主循环共享的变量必须使用 `volatile` 修饰；
- 复杂数据传输一律使用**单生产者单消费者（SPSC）环形缓冲区（RingBuffer）**，避免关中断带来的系统抖动；32 位平台配合 32 位索引可无锁实现，8 位平台需使用 8 位索引或临界区（见模板注释）。

---

## 6. 深入参考与模板

本规范配套详细的实现参考与开箱即用代码：
- [工程两轨布局与分层指南](references/layout.md)
- [调度器与事件驱动架构指南](references/scheduling.md)
- [Driver-Port 硬件解耦模式详解](references/driver-port.md)
- [防御式编程与安全红线](references/safety-rules.md)
- [通用时间片与事件调度器源码模板](templates/scheduler.h)
- [SPSC 环形缓冲区源码模板](templates/ringbuffer.h)
- [通用外设驱动模板](templates/driver_template.h)
- [系统配置头模板](templates/config_global.h)
- [固件版本头模板](templates/config_version.h)

---

## 7. 编码约定（Project 轨）

- **命名**：类型 `<模块>_t`，操作集 `<模块>_Port_Ops_t`，函数 `<模块>_<动词>`，宏全大写；全局对象以 `g_` 开头，模块内静态对象以 `s_` 开头。
- **大括号**：统一 Allman 风格，左大括号独占一行。
- **注释**：公共接口使用 Doxygen（`@file` / `@brief` / `@param` / `@return`），注释使用中文。
- **错误码**：统一使用 `Drv_Status_t`（`0` 成功、负值失败），禁止用布尔返回值吞掉错误。
- **编码**：UTF-8、LF 换行，禁止使用 VLA 等非 C99 标准特性。

## 8. 验收自检清单

- [ ] 采用两轨布局，Project 轨仅含 `app/`、`bsp/`、`driver/`、`middleware/`、`config/`、`docs/`；
- [ ] `config/config_global.h` 与 `config/config_version.h` 均存在，且未包含任何硬件头文件；
- [ ] 驱动层未包含 `bsp_*`，中间件未包含 `driver/`、`vendor/`；
- [ ] 所有硬件等待循环均使用回绕安全的超时判断；
- [ ] ISR 内无延时、无阻塞等待、无 `printf`/`malloc`/复杂运算；
- [ ] 工程内无 `malloc`/`calloc`/`free`；
- [ ] 周期任务均为非阻塞，长流程已拆分为状态机；
- [ ] 跨中断共享变量已加 `volatile`，多字节数据使用 SPSC 环形缓冲区。
