# 商品卡规范

## 1. 设计原则

- **一个 SKU 一张卡**，文件名就是 `<sku>.md`，便于脚本和 AI 定位。
- **frontmatter 存机器可读事实**，正文存人读的场景、限制和售后。
- **交易字段用扁平数字**：`cost`、`price`、`promo_price`、`stock`。不要写成嵌套 `price: {}`，这样校验脚本不需要 YAML 解析器。
- **`specs` 允许嵌套**，供人和 AI 阅读；校验脚本只检查它是否存在。
- **图片放 `assets/<sku>/`**，正文用相对路径引用，Obsidian 中可直接预览。
- **只写事实**。没测过的参数、没有的认证、没发生的销量和评价，一律不写。

## 2. 文件与目录命名

```text
products/<sku>.md
assets/<sku>/main-01.jpg
assets/<sku>/detail-01.jpg
output/<sku>/titles.json
data/YYYY-Www.csv
```

- `sku` 使用大写字母、数字和连字符，例如 `USB-TTL-CH340N`。
- 图片按用途命名：`main-01` 到 `main-05`、`detail-01` 起、`scene-01`、`size-01`。
- `sku` 同时是商家编码的推荐前缀，例如 `MQ-USBTTL-01`。

## 3. 字段

### 3.1 必填字段

| 字段 | 类型 | 说明 |
|---|---|---|
| `sku` | 字符串 | 唯一 ID，不能重复 |
| `category` | 字符串 | 类目路径，例如 `电子元器件/模块/串口模块` |
| `brand` | 字符串 | 品牌 |
| `model` | 字符串 | 型号 |
| `cost` | 数字 | 到手成本，含包装/耗材，不含运费时可注明 |
| `price` | 数字 | 日常售价 |
| `stock` | 整数 | 可售库存 |
| `target` | 字符串 | 目标人群/使用场景 |
| `keywords` | 字符串或数组 | 核心搜索词，3–8 个 |

### 3.2 推荐字段

| 字段 | 类型 | 说明 |
|---|---|---|
| `merchant_code` | 字符串 | 商家编码，对应淘宝 `outer_id` |
| `promo_price` | 数字 | 活动价，必须 ≥ 成本 |
| `shipping_template` | 字符串 | 运费模板名称 |
| `specs` | 嵌套 map | 电气、尺寸、接口、兼容、包装 |
| `verified_claims` | 列表 | 只写实测过的声明 |
| `certifications` | 字符串或数组 | CE/FCC/RoHS/3C 等，必须真实 |
| `warranty` | 字符串 | 保修/退换政策 |
| `competitors` | 字符串或数组 | 竞品链接或备注 |
| `status` | 枚举 | `草稿` / `待审` / `在售` / `下架` |
| `published_at` | 日期 | 首次上架日期 |
| `item_id` | 字符串 | 淘宝商品 ID，发布后回填 |

## 4. 完整示例

```markdown
---
sku: USB-TTL-CH340N
merchant_code: MQ-USBTTL-01
category: 电子元器件/模块/串口模块
brand: Maiooo
model: CH340N
cost: 6.8
price: 19.9
promo_price: 16.9
stock: 320
shipping_template: 默认快递
specs:
  chip: CH340N
  interface: USB-C
  output: 3.3V / 5V 可选
  pins: VCC GND TX RX
  size: 28 × 15 mm
  weight: 5 g
  compatibility: Windows / macOS / Linux
  includes: 模块 ×1，杜邦线 ×4
verified_claims:
  - 3.3V/5V 双电压，实测可切换
  - Windows 10 免驱识别，实测通过
certifications: RoHS
warranty: 7 天无理由，30 天质量问题换新
target: 单片机初学者、维修调试、工控现场
keywords: USB转TTL, CH340, 串口模块, 下载器
competitors:
  - https://item.taobao.com/...
status: 在售
---

## 使用场景

- 给单片机下载程序、看串口日志。
- 维修时临时引出 TTL 串口。
- 工控现场调试设备。

## 已知限制

- 输出电流有限，不适合直接给大功率设备供电。
- 3.3V/5V 通过跳线选择，插拔前先确认电压。
- macOS 新版可能需要手动安装驱动（以实测为准）。

## 售后与 FAQ

- 驱动下载：见包装二维码/店铺公告。
- 接线错误导致损坏不在保修范围。
- 退换货按店铺政策执行。
```

## 5. 正文写法

正文不参与机器校验，但会进入 AI 上下文，直接影响文案质量：

- **使用场景**：写“谁、在什么情况下、解决什么问题”，不要写“用途广泛”。
- **已知限制**：主动写兼容性、电压、温度、驱动、接线注意事项，减少售后。
- **售后与 FAQ**：把真实退换货政策、常见故障、驱动获取方式写清楚。
- **竞品差异**：写“我们不同在哪”，不要贬低竞品。

## 6. 质量规则

1. `verified_claims` 只写你亲自测过或供应商书面确认过的内容。
2. 认证必须真实；没有认证就不写，不要用“符合 CE 标准”暗示已认证。
3. `price` 和 `promo_price` 必须 ≥ `cost`；活动价还要覆盖运费和平台扣点。
4. `stock` 必须是非负整数；预售或缺货要写 `status: 待审/下架`，不要写虚假库存。
5. 图片必须能对应实物；主图不得用 AI 重绘 PCB、器件、丝印或接口。
6. 一个 SKU 一张卡；不同颜色/长度/套餐用不同 SKU，不要混在一张卡里。
