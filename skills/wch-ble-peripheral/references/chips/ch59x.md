# CH59x（CH592 等）芯片页 — 待验证

状态：⏳ 待验证。**本页不提供可直接使用的硬参数**；动手前必须按下方清单
用官方 EVT 逐项核实，禁止套用 CH58x 的时钟/内存/库名/基线。

适用：CH592 及 CH59x 系列其他型号（以官网为准）。

## 已知背景（初步判断，均需 EVT 核实）

- 较新系列，协议栈特性与外设配置可能与 CH58x 有差异，库名待核实。
- GAPRole/GAPBondMgr/GATT/TMOS API 预计与 CH58x 同构，代码模式可参考
  [../ble-patterns.md](../ble-patterns.md)，但编译前以 EVT 头文件为准。

## 待核实清单（拿到 EVT 后逐项填写）

| 项 | 来源 | 结果 |
| --- | --- | --- |
| 时钟要求（SetSysClock 取值） | EVT Peripheral 示例 | 待核实 |
| BLE 初始化函数名 | EVT BLE 头文件 | 待核实 |
| BLE_MEMHEAP_SIZE 最小/默认值 | EVT CONFIG.h | 待核实 |
| BLE_SNV_ADDR / data flash 布局 | EVT CONFIG.h + 手册 | 待核实 |
| RAM/Flash 上限 | 手册 | 待核实 |
| 协议栈库/ISP 库名、链接脚本 | EVT 工程 | 待核实 |
| -march/-mabi、包含路径 | EVT .cproject | 待核实 |
| 外设驱动命名与排除表 | EVT 外设库目录 | 待核实 |
| 调试串口号/引脚 | EVT 调试代码 | 待核实 |
| PHY/协议栈特性 | 手册 | 待核实 |

## 验证流程

1. 沁恒官网下载 CH59x EVT（搜「CH592 EVT」等）。
2. 复制 EVT Peripheral 示例到两轨制目录（vendor 只读）。
3. 按 [../build-verify.md](../build-verify.md) 通用流程命令行编译链接。
4. 填上表、记录 FLASH/RAM 基线，把 SKILL.md 矩阵中本系列改为「已验证」。
