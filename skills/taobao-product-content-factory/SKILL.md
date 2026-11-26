---
name: taobao-product-content-factory
description: 淘宝/天猫卖家的本地商品中台与 AI 内容工厂。把商品参数、价格、库存、实测声明整理成 Markdown 商品卡，批量生成淘宝标题、卖点、短标题、详情页文案、主图简报、SVG 引脚/接线图和短视频脚本，并在发布前做事实、违禁词、价格与图片合规校验。当用户提到本地商品库、商品卡、批量写标题/卖点/详情页、商品资料整理、淘宝上架文案、AI 内容工厂、DIY 电子类目商品管理时使用；初始化商品中台工作区或检查商品资料完整性时也使用。
---

# 淘宝商品中台与 AI 内容工厂

把商品事实沉淀为本地商品卡，再从商品卡派生淘宝标题、卖点、详情页、主图简报、技术图和视频脚本。核心是**事实与文案分离**：AI 只翻译事实，不创造参数。

## 何时使用

- 建立或整理本地商品库，一个 SKU 一张卡
- 批量生成或优化淘宝标题、卖点、短标题、详情页
- 生成主图简报、SVG 引脚图/接线图、短视频脚本
- 发布前检查参数、违禁词、价格、图片与认证合规
- 根据周数据提出标题、主图、价格、详情页实验

不负责：调用淘宝开放平台 API、自动提交发布、抓取竞品数据。发布动作必须由用户确认。

## 工作区结构

```text
<workspace>/
├─ AGENTS.md                  # 本工作区的执行规则
├─ products/
│  ├─ _template.md            # 商品卡模板
│  └─ <sku>.md                # 一个 SKU 一张卡
├─ assets/
│  └─ <sku>/                  # 该 SKU 的图片、视频素材
├─ knowledge/
│  ├─ brand-voice.md          # 品牌语气
│  ├─ category-rules.md       # 类目必填参数与规则
│  ├─ banned-words.txt        # 违禁词/高风险词
│  └─ top-listings.md         # 优秀商品拆解
├─ prompts/                   # 标题/卖点/详情页/主图/视频提示词
├─ output/
│  └─ <sku>/                  # 生成结果，不改商品卡
└─ data/
   └─ YYYY-Www.csv            # 每周生意参谋数据
```

## 六条硬规则

1. **商品卡是唯一事实源**。参数、认证、销量、评价、优惠只能来自商品卡或用户本轮提供的事实。
2. **`verified_claims` 只写实测过的声明**。AI 不得把它扩写成未验证的绝对化承诺。
3. **所有生成物先写入 `output/<sku>/`**，不得直接修改商品卡或已上架商品。
4. **标题按 ≤30 个汉字控制**，以后台实时计数为准；违禁词以 `knowledge/banned-words.txt` 为准，命中即人工复核。
5. **主图必须实拍或官方渲染**。禁止 AI 重绘 PCB、器件、丝印、接口；技术图用 SVG。
6. **价格不得低于成本**。改价、改库存、发布前必须给出 diff 并由用户确认。

## 快速开始

### 1. 初始化工作区

如果当前目录没有 `products/` 和 `knowledge/`，先问用户把工作区放在哪里，再运行：

```powershell
pwsh -NoProfile -ExecutionPolicy Bypass -File "<skill-dir>/scripts/init-workspace.ps1" -Target "<workspace>"
```

没有 `pwsh` 时把 `pwsh` 换成 `powershell`。目标目录非空时脚本会拒绝覆盖；用户确认后才加 `-Force`。也可以手动复制 `assets/workspace-template/` 的内容。

### 2. 建商品卡

复制 `products/_template.md` 为 `products/<sku>.md`，按 `references/product-card-schema.md` 填写。只填用户给出的事实；缺少关键字段（成本、售价、库存、核心参数、实测声明）时先问，不要猜。图片放到 `assets/<sku>/`，正文用相对路径引用，例如 `../assets/<sku>/main-01.jpg`。

### 3. 生成内容

按任务读取：

- 商品卡：`products/<sku>.md`
- 知识库：`knowledge/brand-voice.md`、`category-rules.md`、`banned-words.txt`、`top-listings.md`
- 对应提示词：`prompts/title.md` 等

工作区未初始化时，使用 `assets/workspace-template/prompts/` 下的同名提示词。

输出到 `output/<sku>/`：

| 文件 | 内容 |
|---|---|
| `titles.json` | 5 个标题、角度、理由、关键词 |
| `selling-points.md` | 3–5 条卖点、短标题、卖点词 |
| `detail.md` | 详情页 8 模块 |
| `image-brief.md` | 5 张主图简报 |
| `video-script.md` | 15/30 秒脚本 |
| `pinout.svg` / `wiring.svg` | 引脚图/接线图（需要时） |
| `detail.html` | 750px 详情页排版（需要时） |

### 4. 校验

运行：

```powershell
pwsh -NoProfile -ExecutionPolicy Bypass -File "<workspace>/scripts/validate-products.ps1" -Root "<workspace>"
```

如果工作区没有 `scripts/validate-products.ps1`，改用本 skill 的 `<skill-dir>/scripts/validate-products.ps1`。

脚本检查必填字段、SKU 重复、价格低于成本、库存、素材目录、标题长度、违禁词和标题重复。先修 ERROR，再人工复核 WARN。随后按 `references/review-checklist.md` 逐项确认。

### 5. 发布

默认人工复制粘贴。若使用浏览器半自动填表，只填到“提交”前，由用户确认。发布后把 `item_id`、`published_at`、`url` 记录到 `output/<sku>/publish-record.md`。

### 6. 数据回流

每周把生意参谋数据存为 `data/YYYY-Www.csv`，按 `references/data-loop.md` 分析。一次只改一个变量（标题/主图/价格/详情页），观察 7 天。

## 商品卡速查

| 字段 | 说明 |
|---|---|
| `sku` | 唯一 ID，同时用于素材/输出目录 |
| `merchant_code` | 商家编码，对应淘宝 `outer_id` |
| `category` | 类目路径 |
| `brand` / `model` | 品牌/型号 |
| `cost` / `price` / `promo_price` | 成本/日常价/活动价，数字，扁平字段 |
| `stock` | 可售库存 |
| `shipping_template` | 运费模板 |
| `specs` | 电气、尺寸、接口、兼容、包装 |
| `verified_claims` | 实测声明，只写验证过的 |
| `certifications` / `warranty` | 认证/保修 |
| `target` / `keywords` | 目标人群/关键词 |
| `competitors` | 竞品链接或备注 |
| `status` | 草稿/待审/在售/下架 |

完整字段和示例见 `references/product-card-schema.md`。

## 内容产线

| 产线 | 提示词 | 关键约束 |
|---|---|---|
| 标题 | `prompts/title.md` | 5 个角度，≤30 字，不堆词 |
| 卖点 | `prompts/selling-points.md` | 场景 + 参数 + 结果，拒绝空话 |
| 详情页 | `prompts/detail-page.md` | 8 模块，参数/接线必须真实 |
| 主图 | `prompts/image-brief.md` | 实拍优先，AI 只做背景 |
| 视频 | `prompts/video-script.md` | 15/30 秒，可拍 |
| 技术图 | 直接用 SVG | 引脚定义明确，不猜 |

写作方法、标题公式和电子类目细节见 `references/content-playbook.md`；平台规则见 `references/taobao-rules.md`。

## 输出要求

- 所有中文文案直接可粘贴，不夹带解释。
- JSON 输出使用 UTF-8，字段稳定；Markdown 输出用二级标题分模块。
- 每个输出文件开头写 `<!-- sku: ... | generated: YYYY-MM-DD -->`，便于追溯。
- 生成后列出“不确定/需要用户确认”的点，不要自行假设。

## 完成标准

- 校验脚本无 ERROR
- 标题不超长、无违禁词、无重复
- 所有参数能在商品卡中找到出处
- 价格 ≥ 成本，库存和发货时效真实
- 图片产品不变形，字体和素材可商用
- 用户已确认发布内容

## 资源

按任务按需读取，不要一次性全部加载。

- `references/product-card-schema.md`：商品卡字段、示例、命名规则
- `references/content-playbook.md`：标题/卖点/详情页/主图/视频/SVG 写法
- `references/taobao-rules.md`：平台规则与合规边界
- `references/review-checklist.md`：发布前检查清单
- `references/data-loop.md`：周数据回流与实验方法
- `assets/workspace-template/`：可直接复制的商品中台工作区
- `scripts/init-workspace.ps1`：初始化工作区
- `scripts/validate-products.ps1`：商品卡与标题校验
