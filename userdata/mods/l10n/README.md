# 外置语言包

每种外置语言使用一个目录。主程序内置简体中文 `hans`、繁体中文 `hant` 和英语 `en`。日语 `ja` 是示例语言包。

```text
l10n/
  ja/
    manifest.json       语言标识和显示名称
    ui.json             界面及内容翻译
    names/
      flags.json        置旗地自动命名
      people.json       独立的氏族与名字抽取池
```

把语言包放在 `userdata/mods/l10n` 的子目录中。每个语言包需要 `manifest.json`，并至少提供 `ui.json`、`names/flags.json` 或 `names/people.json` 中的一项。

## manifest.json

```json
{
  "schemaVersion": 1,
  "code": "ja",
  "label": "日本語",
  "nameFallback": "en"
}
```

- `code` 是稳定的语言标识，建议与目录名相同。可使用 ASCII 字母、数字、连字符和下划线，最多 31 字节。匹配时忽略大小写，并将下划线视为连字符。已注册的区域语言优先于它的语言前缀。简体中文、英文和繁体中文的抽取池位于 `content/data/world/names`。
- `label` 是语言的显示名称。
- `nameFallback` 选填，可用 `hans`、`hant` 或 `en`，默认 `en`。它用于回退缺失的地名词条。
- `cultures` 选填，供具有姓名池的语言包声明文化模板。每项包含 `name`、0 到 100 的整数 `expansion_willingness`、`ritual`，以及带 `name`、`month`、`day` 的 `festival`。节庆日期按游戏内当地公历年重复。省略时使用语言名称和默认习俗。

目录名可以使用 Unicode。所有 JSON 文件使用 UTF-8，可以带 BOM。文件内不能包含 NUL 字节。

## UI 与命名分别装载

在 `ui.json` 中使用平面的字符串键值对象，例如 `{"nav.home":"表紙"}`。已有词条缺失、值为空或格式不匹配时，界面使用内置简体中文文案。

带格式参数的词条须保留参数的类型、个数和顺序，例如原文中的 `%s`、`%d` 和 `%.1f`。字段宽度和精度可使用最多三位数字。格式词条中的百分号写成 `%%`，普通文案中的百分号直接写成 `%`。扫描语言包时会检查格式词条。

## names/people.json

- `clans` 和 `given` 各自是 1 至 4096 项的字符串数组，分别用于抽取氏族名和人偶名。每项按数组出现次数参与抽取。
- 置旗地文化的主要语言决定抽取池。提供有效姓名池的语言在创建页勾选后可以参与自动文化生成，也可在游戏内自定义文化时选用。抽中的文字按原文写入存档，切换界面语言或更新语言包后仍保留。新生人偶初始无名。

```json
{
  "clans": ["青木", "森"],
  "given": ["千尋", "蓮", "真琴"]
}
```

日文示例在 [姓名池](ja/names/people.json) 和 [文化模板](ja/manifest.json) 中提供完整配置。

## names/flags.json

命名词条使用独立的平面对象。

- `format` 是置旗地模板，须包含 `{climate}` 和 `{terrain}` 两个占位符。
- `climate.1` 至 `climate.5` 对应常年冰封、寒带、温带、亚热带、热带。
- `terrain.<材质>.<形态>` 的材质编号 0 至 5 对应承托物、岩、土壤、盐碱土壤、沙、砾。形态编号 1 至 5 对应平坦、凹地、隆起、陡峭、雕刻。
- `fallback.0` 至 `fallback.3` 提供类型未知、无效或模板无法展开时的通用自动名。
- `leader.format` 可使用 `{place}` 插入地名。`leader.strip` 可先去掉地名末尾指定的文字。

下例包含部分词条。

```json
{
  "format": "{climate}{terrain}の地",
  "climate.2": "寒冷な",
  "terrain.4.1": "砂原",
  "fallback.0": "遠野の地",
  "fallback.1": "初見の地",
  "fallback.2": "新垣の地",
  "fallback.3": "未名の地"
}
```

[日文命名词表](ja/names/flags.json)可作为新语言的起点。命名模板的占位符使用花括号。
提供旗地命名表或姓名池的语言会进入创建器的语言列表。混合地名按阵营 ID 确定性选择候选语言。

地名默认使用创建页所选语言。自动地名生成后连同选用的地名风格写入存档。
切换界面语言、更新或移除语言包不会修改已保存的地名；新生成阵营才会使用当前可用词表。
显式自定义名称优先于自动名；类型无效时使用通用自动名。
