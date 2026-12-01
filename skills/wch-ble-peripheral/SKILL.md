---
name: wch-ble-peripheral
description: WCH（沁恒）BLE 芯片 BLE 从机 Peripheral 固件开发模板经验，覆盖 CH57x（CH571/CH573/CH579）、CH58x（CH582/CH583）、CH585/CH584、CH59x（CH592）、CH32V208 等可编程 BLE SoC。用于新建或修改 WCH BLE 工程：两轨制目录（vendor 只读 + app/bsp/config）、TMOS 事件驱动、GAPRole/GAPBondMgr/GATT 服务全流程（广播、连接参数更新、2M PHY、MTU、配对绑定、通知）、MounRiver 命令行编译链接验证与已知坑。触发场景：CH571、CH573、CH579、CH582、CH583、CH585、CH592、CH32V208、WCH BLE、沁恒蓝牙、libCH58xBLE、libCH57xBLE、TMOS、MounRiver 工程。不适用于 CH9141/CH9143 等固定功能透传芯片（无固件开发）。
---

# WCH BLE 从机开发模板（全系通用）

## Overview

从 CH582F BLE 连接测试工程提炼的可复用经验：目录硬约束、启动顺序、
BLE 全流程代码模式、构建验证方法与踩坑清单。方法论适用于 WCH 全系
可编程 BLE 芯片；**芯片专属硬事实（时钟、内存、库名、链接基线）只记录在
`references/chips/` 对应页，且只有用该芯片 EVT 实测编译通过后才标「已验证」**。
遇到「待验证」芯片时，先按该页清单用 EVT 核实，禁止套用 CH58x 参数。

## 芯片支持矩阵

| 系列 | 型号 | 协议栈库 | 状态 | 芯片页 |
| --- | --- | --- | --- | --- |
| CH58x | CH582/CH583 | libCH58xBLE.a（V2.1）+ ISP583 | ✅ 已验证 | [chips/ch58x.md](references/chips/ch58x.md) |
| CH57x | CH571/CH573、CH579（以太网+BLE） | 待核实 | ⏳ 待验证 | [chips/ch57x.md](references/chips/ch57x.md) |
| CH59x | CH592 等 | 待核实 | ⏳ 待验证 | [chips/ch59x.md](references/chips/ch59x.md) |
| CH585 | CH585/CH584 | 待核实 | ⏳ 待验证 | [chips/ch585.md](references/chips/ch585.md) |
| CH32V208 | CH32V208 | 待核实 | ⏳ 待验证 | [chips/ch32v208.md](references/chips/ch32v208.md) |

其他新型号以官网 BLE 产品线为准；遇到时先按「新芯片接入流程」建待验证页。
CH9141/CH9143 等为固定功能透传芯片，无固件开发，不在本 skill 范围。

## 两轨制目录（硬约束）

```
vendor/       【只读】WCH 官方代码，禁止修改；升级 SDK 整目录替换
  cmsis/ startup/ periph/ ble/ ble_hal/ linker/   （子目录划分按芯片 EVT 体系）
app/          应用层：app_main.c、ble/app_ble.c、ble/profile/
bsp/          板级层：bsp_init.c/h、bsp_pinmap.h（引脚定义唯一入口）
config/       CONFIG.h（BLE 内存池/SNV/MAC/缓冲）
schematic/    板卡资料 + board_facts.md（硬件事实单一事实源）
driver/       新增自定义驱动（不得依赖具体芯片）
middleware/   纯软件组件（不得依赖具体芯片）
```

依赖只允许自上而下：`app → bsp/config/BLE API`，`bsp → vendor/config`。
- 禁止在 `app/` 直接操作 GPIO/外设寄存器，硬件访问统一走 `bsp/`。
- 引脚定义只写在 `bsp/bsp_pinmap.h`，且必须与 `schematic/board_facts.md` 一致。
- `vendor/` 内文件多为 GBK 编码，保持原编码不动；自有代码 UTF-8 + C99 +
  Allman + 中文 Doxygen 注释，命名 `Module_Function`。
- 厂商文件一律从对应芯片 EVT 复制，不要凭记忆重写。

## 启动顺序（不可乱序）

```c
BSP_Init();                  /* SetSysClock(...) — 时钟要求见芯片页（CH58x：PLL 60MHz）；
                                DEBUG=1 时初始化调试串口（printf 重定向，串口号见芯片页） */
<CHIP>_BLEInit();            /* 协议栈底层，必须在 HAL 之前（CH58x：CH58X_BLEInit） */
HAL_Init();                  /* RTC 时基、射频校准 */
GAPRole_PeripheralInit();
AppBle_Init();               /* 广播数据、GATT 服务、TMOS 任务注册 */
Main_Circulation();          /* while(1){ TMOS_SystemProcess(); }，标 __HIGH_CODE */
```

协议栈内存池在 app_main.c 定义，4 字节对齐、全生命周期有效
（`BLE_MEMHEAP_SIZE` 最小/默认值见芯片页）：

```c
__attribute__((aligned(4))) uint32_t MEM_BUF[BLE_MEMHEAP_SIZE / 4];
#if(defined(BLE_MAC)) && (BLE_MAC == TRUE)
const uint8_t MacAddr[6] = {...};   /* BLE_MAC=TRUE 时才需要 */
#endif
```

## TMOS 事件驱动规则

- 应用任务：`taskId = TMOS_ProcessEventRegister(handler)`；事件位自定义
  （0x0001 起），不得与 `SYS_EVENT_MSG(0x8000)` 冲突。
- 周期任务用 `tmos_start_task(taskId, evt, MS1_TO_SYSTEM_TIME(ms))` 自续期；
  停止用 `tmos_stop_task`。回调与中断中禁止阻塞、禁止长延时。
- 协议栈消息经 `SYS_EVENT_MSG` 投递：`tmos_msg_receive` → 处理 →
  `tmos_msg_deallocate`，必须释放。
- 初始化完成后用 `tmos_set_event(taskId, EVT_START_DEVICE)` 延迟启动设备，
  不在初始化上下文直接 `GAPRole_PeripheralStartDevice`。
- 禁止 malloc/free，全部静态内存。

## BLE 配置要点（config/CONFIG.h + 工程宏）

| 项 | 说明 |
| --- | --- |
| `BLE_MEMHEAP_SIZE` | 协议栈 RAM，最小/默认值见芯片页 |
| `BLE_BUFF_MAX_LEN` | 工程宏（.cproject）设 247 → ATT MTU 247；默认 27 → MTU 23 |
| `BLE_SNV` | TRUE 才能存绑定信息；`BLE_SNV_ADDR` 用 data flash，地址/布局见芯片页 |
| `CLK_OSC32K` | 1=内部 32K（无外部晶振时）；外部 32768Hz 填 0（选项见芯片页） |
| `HAL_SLEEP` | 低功耗默认 FALSE，启用需另行验证 |
| `DEBUG=1` | 工程宏，printf 重定向调试串口（串口号见芯片页） |

## 构建验证

MounRiver Studio 为主（打开根目录 → Build → WCH-Link Download）。
命令行全量编译 + 链接自检的通用流程、脚本骨架、`.cproject` sourceEntries
规则见 [references/build-verify.md](references/build-verify.md)；
工具链参数、排除表、链接库、FLASH/RAM 基线**必须取自对应芯片页**。
新增源文件后必须在 `.cproject` 补包含路径/源目录（托管构建不自动扫描）。

## 踩坑速查（高频日志必须去重/限频）

1. **空固件（hex 仅 13 字节）**：MRS3 按 `sourceEntries` 生成排除表，根条目
   `excluding` 排除的目录必须有**同名**源条目重新纳入（如 `name="vendor"`），
   只写 `vendor/cmsis` 子条目无效。症状：链接警告 `cannot find entry symbol _start`。
2. **scanRspData 长度字节** = 类型 1 字节 + 数据长度；广播/扫描响应各 ≤ 31 字节，
   改设备名必须同步改长度字节与字符数组。
3. **newlib-nano 不支持 %f**：日志禁用浮点格式，连接间隔换算整数 ms 打印。
4. **收不到通知**：先确认主机已写 CCCD 开通知；通知 payload ≤ MTU-3。
5. **写入失败 ATT 0x0D**：写长度超过特征值 LEN 上限；变长特征值要
   `1 <= len <= LEN` 校验并记录实际长度，读回调返回实际长度（模式见参考）。
6. **断开 reason=0x08**：监督超时，查距离/干扰/供电；0x13 主机主动断、
   0x16 本机主动断、0x3E 连接建立失败。
7. **配对**：MITM + DISPLAY_ONLY 时 PasscodeCB 里必须
   `GAPBondMgr_PasscodeRsp(connHandle, SUCCESS, passkey)`，主机输入同值；
   绑定存 SNV 后重连免配对；`GATT_PERMIT_AUTHEN_READ` 特征值配对后才可读。
8. **扫描请求刷屏**：`TGAP_ADV_SCAN_REQ_NOTIFY` 打开后附近设备每秒多次
   SCAN_REQ，用 MAC 环形缓存去重，同一地址只打印首次。

## 新芯片接入流程

1. 从沁恒官网获取该芯片官方 EVT（搜「型号 EVT」）。
2. 建 `references/chips/<系列>.md`，按页内「待核实清单」逐项核实填写
   （只写 EVT/手册中确认的内容，不凭印象填参数）。
3. 复制 EVT Peripheral 示例到两轨制目录，命令行编译链接通过，记录 FLASH/RAM 基线。
4. 更新本文件矩阵状态为「已验证」。

## Resources

- [references/ble-patterns.md](references/ble-patterns.md) — BLE 全流程代码模式：
  广播数据、连接状态机、参数更新/PHY/MTU/RSSI、通知发送、配对绑定回调、
  变长特征值读写、断开原因表。改 BLE 行为前先读。
- [references/build-verify.md](references/build-verify.md) — 命令行编译链接
  验证通用流程、脚本骨架、.cproject sourceEntries 规则。
- [references/chips/](references/chips/) — 分芯片硬事实页：
  [ch58x](references/chips/ch58x.md)（已验证）、
  [ch57x](references/chips/ch57x.md)、[ch59x](references/chips/ch59x.md)、
  [ch585](references/chips/ch585.md)、[ch32v208](references/chips/ch32v208.md)（待验证）。
