# 安装器（Installer）

Windows WinForms 单文件安装器，负责：

- 自动探测 Steam 库中的游戏目录（注册表 + `appmanifest_1161770.acf`）
- 用 **SHA256** 识别游戏 exe 版本（游戏 exe 无版本资源）
- 一键安装 / 卸载
- 安装时把原版 `xinput1_3.dll` 备份为 `xinput1_3_orig.dll`，卸载时还原
- 权限不足时提示以管理员身份重试

## 文件

| 文件 | 说明 |
|---|---|
| `Installer.cs` | 全部源码（单文件，无外部依赖） |
| `build.ps1` | 一键打包 + 编译 |
| `payload/` | 内嵌资源（不提交字体与 DLL，构建前自行放入） |

## payload 需要的内容

| 文件 | 来源 |
|---|---|
| `xinput1_3.dll` | `proxy/` 编译产物 |
| `obf_zh_dict.txt` | `dict/` |
| `obf_font.ttf` | 霞鹜文楷等 OFL 字体 |

> **不要**把原版 `xinput1_3_orig.dll` 放进 payload。安装器会在安装时
> 从游戏目录自动备份，避免分发游戏原始文件。

## 构建

```powershell
powershell -ExecutionPolicy Bypass -File build.ps1
```

输出：`汉化安装器.exe`（内嵌 payload.zip）。

## 版本识别

游戏 `OBF-Win64-Shipping.exe` 没有文件版本资源，因此用 SHA256 映射：

```csharp
KnownBuilds = {
    { "8321F7108C45164DBF24CD2CA9BA2B25715DE86339ADF3BFEF61E9B7F9932597", "0.761.13" }
};
```

游戏更新后：算出新 exe 的 SHA256，加入映射；未知版本会提示「版本未知」并允许用户选择继续。

## 其他参数

| 参数 | 作用 |
|---|---|
| `--path "<游戏目录>"` | 指定游戏目录，跳过自动探测 |
| `--silent` | 静默模式，无弹窗（返回码 0 成功 / 1 失败） |
| `--uninstall` | 静默卸载 |
| `--detect` | 仅探测目录，写入 `detect.log` |
