# 通用单片机（MCU）固件架构设计规范 Skill

这是一套可直接用于各类单片机裸机固件开发的通用软件架构规范与参考实现。

## 🎯 核心目标

1. **划清代码边界**：分开业务、板级组装、器件协议与芯片专属实现。
2. **约束等待和响应**：为硬件等待设上界，按响应时限分配任务和中断预算。
3. **保证代码可维护**：两轨布局、Allman 大括号、`<模块>_<动词>` 命名与模块状态封装。
4. **提升代码复用率**：更换单片机平台时，在协议和接口契约得到满足的条件下减少上层业务与通用驱动的改动。

---

## 📂 目录结构

```text
mcu-architecture-skill/
├── SKILL.md                  # Skill 核心规则与规范总览
├── README.md                 # 快速上手指南
├── references/               # 深度技术实现与架构指南
│   ├── layout.md             # 工程两轨布局与分层包含规则
│   ├── scheduling.md         # 时间片轮询 + 事件队列 + 状态机实现细节
│   ├── driver-port.md        # Driver-Port 外设解耦设计模式
│   ├── safety-rules.md        # 有界等待、中断与内存预算
│   └── architecture-boundaries.md # 资源归属、异步操作与平台边界
└── templates/                # 需目标适配验证的 C 语言组件模板
    ├── scheduler.h/.c        # 轻量级时间片调度器与事件队列实现
    ├── ringbuffer.h          # 需目标验证的单读单写（SPSC）环形缓冲区
    ├── driver_template.h/.c  # Driver-Port 同步发送模板
    ├── config_global.h       # 系统参数、全局宏和纯类型声明
    └── config_version.h      # 固件版本与构建信息
```

---

## 🚀 快速上手

1. 按维护责任建立两轨。项目引入的 SDK 保持原样，自有 BSP、驱动、应用和配置放在项目轨。使用[系统配置](templates/config_global.h)与[固件版本](templates/config_version.h)模板建立 `config/` 中的两个头文件，并按项目填写。
2. 按需要引入 [调度器接口](templates/scheduler.h)、[调度器实现](templates/scheduler.c)和[环形缓冲区](templates/ringbuffer.h)。先确定计时源、单生产者和单消费者、索引原子性及内存顺序。多个可能嵌套的 ISR 须先串行化投递或分队列。
3. 在 BSP 组装板级资源。在启用 tick 和投递中断前初始化调度器。使用毫秒调度时由平台提供持续推进的毫秒 tick，并为队满和低功耗恢复定义处理。
4. 在主循环运行 `Scheduler_Run()`，按时限给各任务和事件消费设预算。涉及共享设备或异步外设时，同时检查[资源生命周期与架构决策](references/architecture-boundaries.md)。
