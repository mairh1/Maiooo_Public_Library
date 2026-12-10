# 命令行编译 + 链接验证（通用方法论）

不打开 MounRiver Studio 做全量自检。参数必须与 `.cproject` 托管构建一致。
**芯片专属的工具链路径、编译宏、包含路径、排除表、链接库、内存基线一律取自
[chips/](chips/) 下对应芯片页**；本页只讲通用流程与通用坑。

## 通用流程

1. 读芯片页，取得：GCC 路径、`-march/-mabi`、工程宏、包含路径、
   源文件排除表、链接脚本、ISP/BLE 库名、验证基线。
2. 逐文件编译范围内全部 .c 与启动 .S（参数与 IDE 完全一致）。
3. 链接：`-T <链接脚本> -nostartfiles --specs=nano.specs --specs=nosys.specs
   -Wl,--gc-sections -Wl,--print-memory-usage -l<ISP库> -l<BLE库>`。
4. 对照芯片页基线：链接成功、无 `cannot find entry symbol _start` 警告；
   FLASH/RAM 偏差过大说明源文件范围或宏与 IDE 构建不一致。

## 通用脚本骨架（Git Bash，工程根目录执行；占位符按芯片页取值）

```bash
GCC="<工具链 riscv-none-embed-gcc 完整路径>"
INC="<包含路径，如 -Ivendor/cmsis -Iconfig -Ibsp ...>"
CFLAGS="<-march/-mabi> -Os -fmessage-length=0 -fsigned-char -ffunction-sections -fdata-sections -fno-common <工程宏>"
OUT=obj/verify; mkdir -p "$OUT"

EXCLUDE='<芯片排除正则>'
OBJS=""
for f in $(find <源目录列表> -name '*.c' -o -name '*.S' | grep -Ev "$EXCLUDE"); do
  o="$OUT/$(echo "$f" | tr '/' '_').o"
  "$GCC" $CFLAGS $INC -c "$f" -o "$o" || exit 1
  OBJS="$OBJS $o"
done

"$GCC" <-march/-mabi> -T <链接脚本> -nostartfiles \
  --specs=nano.specs --specs=nosys.specs -Wl,--gc-sections -Wl,--print-memory-usage \
  -L<库目录> -o "$OUT/fw.elf" $OBJS -l<ISP库> -l<BLE库>
```

完整填好的实例（CH58x，已验证）见 [chips/ch58x.md](chips/ch58x.md)。

## .cproject sourceEntries 规则（空固件坑，MRS3 通用）

MRS3 托管构建按 `sourceEntries` 生成排除表：根条目 `excluding` 中排除的
目录，必须再有一条**同名**源条目才会被重新纳入编译；只写子目录条目无效。

症状（缺同名条目时）：vendor 完全不编译、链接警告
`cannot find entry symbol _start`、生成的 hex 仅 13 字节（空固件）。

通用模板（vendor 子目录与排除表按芯片页填写）：

```xml
<sourceEntries>
  <entry excluding="vendor|app|bsp|config" flags="VALUE_WORKSPACE_PATH|RESOLVED" kind="sourcePath" name=""/>
  <entry flags="VALUE_WORKSPACE_PATH|RESOLVED" kind="sourcePath" name="vendor"/>
  <!-- 每个参与编译的 vendor 子目录都要有条目；需排除文件的目录用 excluding -->
  <entry flags="VALUE_WORKSPACE_PATH|RESOLVED" kind="sourcePath" name="app"/>
  <entry flags="VALUE_WORKSPACE_PATH|RESOLVED" kind="sourcePath" name="bsp"/>
  <entry flags="VALUE_WORKSPACE_PATH|RESOLVED" kind="sourcePath" name="config"/>
</sourceEntries>
```

新增顶层源目录后：补同名 sourceEntry + 编译器包含路径，托管构建不会自动扫描。
