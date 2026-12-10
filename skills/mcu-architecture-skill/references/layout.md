# 工程两轨布局与分层包含规则

## 1. 为什么采用“两轨布局”？

在嵌入式固件开发中，直接修改芯片官方生成的 `main.c` 或把业务逻辑写在 `stm32f1xx_it.c` 是绝大多数工程走向混乱的开端。
当芯片官方库版本升级、更换型号或引入第三方协议栈时，混杂修改的代码往往造成难以追踪的冲突。

因此，本项目架构严格执行**两轨布局（Two-Track Layout）**：

### 1.1 Vendor 轨（只读官方轨）
- 包含厂商代码生成工具（CubeMX、MounRiver、Keil Pack 等）自动生成的文件：
  - `Core/` 或 `CMSIS/`：内核支持代码；
  - `Startup/`：汇编启动文件；
  - `Peripheral/`：芯片标准外设库或 HAL 库；
  - `User/` 或工程根目录的默认入口文件。
- **规则**：项目引入的厂商代码保持原样，业务、板级组装和本项目对生成器的配置放在项目轨。原厂维护的 BSP/HAL 可以是项目自有实现，按维护责任区分。

### 1.2 Project 轨（项目自有轨）
- 全小写命名规范，划分为 5 大职能域：
  - `app/`：应用程序业务层，按业务功能分目录（如 `app_sensor`、`app_ui`）；
  - `bsp/`：板级支持包，包括特定电路板的引脚映射（`bsp_pinmap.h`）、电源控制、板级外设挂载；
  - `driver/`：按组件归置外部器件协议核心或片上控制器，例如 `driver/uart`、`driver/w25qxx`。
  - `middleware/`：通用算法与数据结构，与具体硬件 0 关联（如环形队列、调度器、数据帧解包）；
  - `config/`：放置[系统参数、宏和纯类型声明](../templates/config_global.h)，以及[固件版本和构建信息](../templates/config_version.h)。本项目使用 `config_global.h` 与 `config_version.h`。
  - 配置头保持平台无关，可包含标准 C 头。引脚、寄存器和 SDK 头由 BSP 或平台实现包含。配置头只声明类型或定义宏。

---

## 2. 单向分层包含规范

约束按代码职责应用。编译依赖指向下列接口，运行时通过契约调用已绑定的实现。

```text
app              → BSP、公开驱动 API、middleware、config
BSP 组装         → 驱动 API、port 契约、平台绑定接口、config
外部器件核心     → 自身 API、port 契约、驱动配置
port 实现        → 同一 port 契约、片上控制器 API 或 Vendor SDK、配置
片上控制器实现   → 芯片头、寄存器接口或 Vendor SDK、配置
middleware       → 自身抽象接口和 config
```

### 常见违规与整改方案：

| 错误示范 | 违规原因 | 正确改造方式 |
| :--- | :--- | :--- |
| `driver/oled/oled.c` 中包含 `bsp_pinmap.h` | 驱动层依赖了具体的某块开发板引脚，换板子驱动直接报错 | 在驱动内部定义 `port` 函数指针或操作句柄，引脚映射在 `bsp_oled.c` 中绑定传入 |
| `middleware/protocol.c` 中直接调用 `USART1_Send()` | 中间件被硬件绑定，无法在 PC 模拟器上跑单元测试 | 协议解析完成后只将待发送帧存入输出缓冲区，由上层 app 或 bsp 调用发送 |
| `bsp_led.c` 包含 `app_alarm.h` | 底层反向依赖顶层业务 | 通过事件分发或状态机反向解耦，BSP 只向上汇报按键或向下提供控制接口 |
