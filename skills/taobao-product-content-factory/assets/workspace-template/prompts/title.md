# 任务：生成淘宝标题

## 输入

- `products/<sku>.md`
- `knowledge/brand-voice.md`
- `knowledge/category-rules.md`
- `knowledge/banned-words.txt`
- 可选：`knowledge/top-listings.md`

## 规则

1. 只使用商品卡中的事实，不补充未提供的参数、认证、销量、评价。
2. 生成 5 个标题，角度分别为：搜索词优先、场景优先、参数优先、问题解决、品牌/差异。
3. 每个标题 ≤30 个汉字，以后台计数为准，预留 2–3 个字符余量。
4. 结构：品牌/型号 + 品类词 + 核心参数 + 场景/人群 + 差异点。
5. 不堆砌关键词，不重复同一词，不用符号硬凑长度。
6. 不出现违禁词和绝对化用语。
7. 英文/数字保留原样，单位统一。

## 输出

写入 `output/<sku>/titles.json`：

```json
{
  "sku": "<sku>",
  "generated_at": "YYYY-MM-DD",
  "titles": [
    {
      "title": "...",
      "angle": "搜索词优先",
      "reason": "覆盖哪些关键词、为什么这样排",
      "keywords": ["...", "..."]
    }
  ],
  "uncertainties": ["需要用户确认的点"]
}
```

## 自检

- 5 个标题角度不同。
- 每个标题的参数都能在商品卡中找到。
- 没有违禁词、没有虚构承诺。
- 长度不超限。
- 列出所有不确定点，不要自行假设。
