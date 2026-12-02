# Breeders of the Nephelym 简体中文汉化

> 《Breeders of the Nephelym》非官方简体中文补丁
> 适配游戏版本 **0.761.13**（Steam appid 1161770）

[![Game Version](https://img.shields.io/badge/game-0.761.13-blue)]()
[![Entries](https://img.shields.io/badge/entries-19.6k-brightgreen)]()
[![License](https://img.shields.io/badge/code-MIT-green)](LICENSE)
[![Translation](https://img.shields.io/badge/translation-CC%20BY--NC--SA%204.0-lightgrey)](LICENSE-译文.md)

---

## 简介

本汉化采用 **运行时代理 + 文本 Hook** 的方式注入中文，不修改游戏本体资源，可一键安装与卸载。

| 项目 | 说明 |
|---|---|
| 文本规模 | 约 **19,600 条**词条 |
| 覆盖范围 | 界面、对话、物品、任务、种族名、地名 |
| 字体 | 内置 [霞鹜文楷](https://github.com/lxgw/LxgwWenKai)（OFL 1.1） |
| 安装 | 一键安装器，自动识别 Steam 库与游戏版本 |
| 卸载 | 一键还原原版 DLL |

> 本汉化免费，禁止任何形式的售卖。

---

## 下载

前往 [**Releases**](../../releases) 下载最新的汉化包。

下载后解压，运行 `汉化安装器.exe` 即可。

---

## 安装

1. **完全退出游戏**
2. 运行 `汉化安装器.exe`
3. 程序会自动检测游戏目录并显示版本（0.761.13 为绿色）
4. 点「安装汉化」
5. 启动游戏

## 卸载

- 运行游戏目录下的 `卸载汉化.exe`，或
- 再次打开安装器 → 点「卸载汉化」

卸载会删除汉化文件，并用安装时备份的原版 `xinput1_3.dll` 还原。

---

## 兼容性

| 游戏版本 | 状态 |
|---|---|
| **0.761.13** | ✅ 完全适配 |
| 0.766.4 | ❌ 重构了文本系统，无法匹配 |
| 其他 | ⚠️ 未测试 |

游戏更新后请先卸载汉化，等待适配版本。

---

## 已知限制

| 限制 | 说明 |
|---|---|
| 商店门牌 | `Milk` / `Clothes` / `Ranch` / `Daily Toy!` 使用独立字体，中文会变方块，故保留英文 |
| 交配提示 | `and … have mated!` 由程序硬编码拼接 |
| 存档名字 | 玩家给魔物起的名字存于存档，不随词典变化 |
| 直绘文本 | 少量 Canvas 层文字不经过 `FText::ToString` |

---

## 从源码构建

### 目录结构

```
BOTN-zh/
├─ dict/obf_zh_dict.txt      词典（UTF-8，TAB 分隔）
├─ installer/                安装器（C# WinForms）
├─ proxy/                    DLL 代理（C++ / MinHook）
├─ tools/                    词典维护脚本（Python）
└─ docs/                     使用与二次开发文档、术语表、台词对照
```

### 构建安装器

```powershell
# 需要：payload 目录内含
#   xinput1_3.dll（由 proxy 编译）
#   obf_zh_dict.txt
#   obf_font.ttf（霞鹜文楷）
powershell -ExecutionPolicy Bypass -File installer/build.ps1
```

### 构建 DLL

需要 Visual Studio 2022 Build Tools 与 [MinHook](https://github.com/TsudaKageyu/minhook)：

```bat
cd proxy
build3.bat
```

Hook 位置（0.761.13）：

| Hook | RVA |
|---|---|
| `FText::ToString` | `0xD8160` |
| `FT_New_Memory_Face` | `0x3131F50` |

游戏更新后需重新定位这两个偏移。

### 词典格式

```
English Text<TAB>中文译文
```

- UTF-8，行尾 CRLF
- 多行文本用转义 `\n`
- 修改后约 1 秒热重载，无需重启（DLL 变更除外）

---

## 参与贡献

- 翻译修订：直接改 `dict/obf_zh_dict.txt` 并提 PR
- 漏翻反馈：请附截图 + 游戏版本 + `obf_proxy.log`
- 术语讨论：见 `docs/术语/`

---

## 致谢

- 游戏原作者：[VividVoid](https://store.steampowered.com/app/1161770/)
- 字体：[霞鹜文楷 LXGW WenKai](https://github.com/lxgw/LxgwWenKai)（SIL OFL 1.1）
- 注入框架：[MinHook](https://github.com/TsudaKageyu/minhook)（BSD 2-Clause）

---

## 声明

本汉化为**免费学习交流**用途，不以任何形式售卖。

- 游戏版权归原作者所有，本项目仅做文本与字体替换
- 不包含游戏本体、资源包或破解内容，使用需自备正版游戏
- 因使用本汉化造成的存档异常等问题，作者不承担责任，请自行备份存档

---

## License

- 代码：MIT（见 [LICENSE](LICENSE)）
- 译文：CC BY-NC-SA 4.0（见 [LICENSE-译文.md](LICENSE-译文.md)）
- 字体：SIL OFL 1.1（见 Release 内 `字体授权_OFL.txt`）
