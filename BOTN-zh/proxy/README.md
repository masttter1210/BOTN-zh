# DLL 代理（proxy）

替换游戏目录下的 `xinput1_3.dll`，转发全部 XInput 导出，同时安装文本与字体 Hook。

## 原理

```
游戏启动
  └─ 加载 xinput1_3.dll（本代理）
       ├─ 转发 XInput 序数 1-7、100-103 → xinput1_3_orig.dll
       ├─ Hook FText::ToString      （RVA 0xD8160）    → 按词典替换文本
       └─ Hook FT_New_Memory_Face   （RVA 0x3131F50）  → 替换为中文 TTF
```

## 文本替换流程

1. 精确匹配词典
2. 去首尾空白后再匹配
3. `@MONSTER_RACE@` / Nephelym 反查替换
4. 子串模式（ASCII、8–40 字符、含空格、无冒号）
5. 单词边界替换（仅当文本已含中文）

替换结果写入**按内容分配的稳定内存**，避免游戏保留引用后被覆盖。

## 关键实现细节

| 问题 | 处理 |
|---|---|
| 短文本不翻译 | 模式循环用 `continue` 而非 `break` |
| 名字串台 | `stable_out()`：每个译文分配独立缓冲并按内容缓存 |
| `and` 硬编码 | 中文文本中的 `" and "` 自动替换为「和」 |
| 词典热重载 | 监控 mtime，约 1 秒生效 |

## 编译

需要：

- Visual Studio 2022 Build Tools（`cl.exe`）
- [MinHook](https://github.com/TsudaKageyu/minhook)

```bat
build3.bat
```

产物：`xinput1_3.dll`（约 237 KB）。

## 适配新游戏版本

1. 用 IDA / x64dbg 找到 `FText::ToString` 与 `FT_New_Memory_Face` 的新 RVA
2. 修改 `xinput_proxy.cpp` 顶部的偏移常量
3. 重新编译，放入 `installer/payload/`
4. 更新 `installer/Installer.cs` 中的 SHA256 版本映射

## 文件

| 文件 | 说明 |
|---|---|
| `xinput_proxy.cpp` | 全部源码 |
| `xinput1_3.def` | 导出表 |
| `build3.bat` | 编译脚本 |
