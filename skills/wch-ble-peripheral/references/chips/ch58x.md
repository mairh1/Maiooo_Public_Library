# CH58x（CH582/CH583）芯片页 — 已验证

状态：✅ 已验证（CH582F BLE 连接测试工程实测；工程用 CH583 头文件与协议栈，
CH582/CH583 两者通用）。协议栈为预编译 `libCH58xBLE.a`（V2.1）+ WCH HAL，
ISP 库 `ISP583`。

## 参考资源

- 模板工程：`E:\program\CH32\CH582F\CH582F_BLE_Test`
- 官方 EVT SDK：`E:\program\CH32\资料\CH582_3_EVT`（`EXAM/BLE/` 有 Peripheral、
  Central、BLE_UART、HID 等示例；厂商文件一律从 EVT 复制，不要凭记忆重写）。

## 启动与时钟

- `SetSysClock(CLK_SOURCE_PLL_60MHz)` — **BLE 必须 PLL 60MHz**。
- `CH58X_BLEInit()` 必须在 `HAL_Init()` 之前。
- `DEBUG=1` 时初始化 UART1（printf 重定向，见 `CH58x_sys.c`）；
  模板板调试串口 UART1 PA9。
- 协议栈内存池 `MEM_BUF` 最小 6KB（`BLE_MEMHEAP_SIZE` 默认 6KB），4 字节对齐。

## CONFIG.h / 工程宏

| 项 | 说明 |
| --- | --- |
| `BLE_MEMHEAP_SIZE` | 协议栈 RAM，最小 6KB，默认 6KB |
| `BLE_BUFF_MAX_LEN` | 工程宏（.cproject）设 247 → ATT MTU 247；默认 27 → MTU 23 |
| `BLE_SNV` | TRUE 才能存绑定信息；`BLE_SNV_ADDR` 用 data flash 末 512B |
| `CLK_OSC32K` | 1=内部 32K（无外部晶振时）；外部 32768Hz 填 0 |
| `HAL_SLEEP` | 低功耗默认 FALSE，启用需另行验证 |
| `DEBUG=1` | 工程宏，printf 重定向 UART1 |

## 命令行编译 + 链接验证

不打开 MounRiver Studio 做全量自检。与 `.cproject` 托管构建参数保持一致。
通用方法论见 [../build-verify.md](../build-verify.md)。

### 工具链

MounRiver Studio 3 自带 riscv-none-embed-gcc 8.2.0：

```
E:\MounRiver\MounRiver_Studio3\resources\app\resources\win32\components\WCH\Toolchain\RISC-V Embedded GCC\bin\riscv-none-embed-gcc.exe
```

（同目录另有 GCC12/GCC15 与 arm-none-eabi-gcc，验证用 8.2.0 与 IDE 一致。）

### 编译参数（与 .cproject 一致）

- `-march=rv32imac -mabi=ilp32`
- `-Os -fmessage-length=0 -fsigned-char -ffunction-sections -fdata-sections -fno-common`
- 宏：`-DDEBUG=1 -DBLE_BUFF_MAX_LEN=247`
- 包含路径：`vendor/cmsis vendor/periph/inc vendor/ble vendor/ble_hal/include config bsp app/ble app/ble/profile`

### 源文件范围（排除表）

编译以下目录的 .c 与启动 .S：

| 目录 | 排除 |
| --- | --- |
| vendor/cmsis、vendor/startup | 无 |
| vendor/periph | CH58x_pwm.c、CH58x_spi0.c、CH58x_timer0~3.c、CH58x_uart2.c、CH58x_uart3.c、CH58x_usbdev.c、CH58x_usbhostBase.c、CH58x_usbhostClass.c |
| vendor/ble_hal | KEY.c、LED.c |
| app、bsp | 无（config 只有头文件） |

### 参考脚本（Git Bash，工程根目录执行）

```bash
GCC="/e/MounRiver/MounRiver_Studio3/resources/app/resources/win32/components/WCH/Toolchain/RISC-V Embedded GCC/bin/riscv-none-embed-gcc.exe"
INC="-Ivendor/cmsis -Ivendor/periph/inc -Ivendor/ble -Ivendor/ble_hal/include -Iconfig -Ibsp -Iapp/ble -Iapp/ble/profile"
CFLAGS="-march=rv32imac -mabi=ilp32 -Os -fmessage-length=0 -fsigned-char -ffunction-sections -fdata-sections -fno-common -DDEBUG=1 -DBLE_BUFF_MAX_LEN=247"
OUT=obj/verify; mkdir -p "$OUT"

EXCLUDE='CH58x_pwm|CH58x_spi0|CH58x_timer[0-3]|CH58x_uart[23]|CH58x_usbdev|CH58x_usbhost|KEY\.c|LED\.c'
OBJS=""
for f in $(find vendor/cmsis vendor/startup vendor/periph vendor/ble_hal app bsp -name '*.c' -o -name '*.S' | grep -Ev "$EXCLUDE"); do
  o="$OUT/$(echo "$f" | tr '/' '_').o"
  "$GCC" $CFLAGS $INC -c "$f" -o "$o" || exit 1
  OBJS="$OBJS $o"
done

"$GCC" -march=rv32imac -mabi=ilp32 -T vendor/linker/Link.ld -nostartfiles \
  --specs=nano.specs --specs=nosys.specs -Wl,--gc-sections -Wl,--print-memory-usage \
  -Lvendor/periph -Lvendor/ble -o "$OUT/fw.elf" $OBJS -lISP583 -lCH58xBLE
```

### 验证基线

- 链接成功，无 `cannot find entry symbol _start` 警告。
- FLASH ≈ 148.7 KB（上限 448 KB）；RAM data+bss+stack ≈ 9.3 KB（上限 32 KB）。
- 偏差过大说明源文件范围或宏与 IDE 构建不一致。

### .cproject sourceEntries 模板（本芯片实例）

规则说明见 [../build-verify.md](../build-verify.md) 的 sourceEntries 一节。

```xml
<sourceEntries>
  <entry excluding="vendor|app|bsp|config" flags="VALUE_WORKSPACE_PATH|RESOLVED" kind="sourcePath" name=""/>
  <entry flags="VALUE_WORKSPACE_PATH|RESOLVED" kind="sourcePath" name="vendor"/>
  <entry flags="VALUE_WORKSPACE_PATH|RESOLVED" kind="sourcePath" name="vendor/cmsis"/>
  <entry flags="VALUE_WORKSPACE_PATH|RESOLVED" kind="sourcePath" name="vendor/startup"/>
  <entry excluding="CH58x_pwm.c|CH58x_spi0.c|..." flags="VALUE_WORKSPACE_PATH|RESOLVED" kind="sourcePath" name="vendor/periph"/>
  <entry flags="VALUE_WORKSPACE_PATH|RESOLVED" kind="sourcePath" name="vendor/ble"/>
  <entry excluding="KEY.c|LED.c" flags="VALUE_WORKSPACE_PATH|RESOLVED" kind="sourcePath" name="vendor/ble_hal"/>
  <entry flags="VALUE_WORKSPACE_PATH|RESOLVED" kind="sourcePath" name="app"/>
  <entry flags="VALUE_WORKSPACE_PATH|RESOLVED" kind="sourcePath" name="bsp"/>
  <entry flags="VALUE_WORKSPACE_PATH|RESOLVED" kind="sourcePath" name="config"/>
</sourceEntries>
```
