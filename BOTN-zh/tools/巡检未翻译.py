# -*- coding: utf-8 -*-
"""
巡检脚本：从 obf_proxy.log 提取「未翻译的英文文本」清单。

用法：
    python 巡检未翻译.py                 # 输出到 待翻译清单.txt
    python 巡检未翻译.py --min 5          # 只列出现次数 >= 5 的
    python 巡检未翻译.py --all            # 连引擎噪音一起列（默认过滤）

说明：
    STR 行 = 钩子收到但词典里没有对应译文的字符串。
    脚本会过滤路径、引擎提示、纯数字、占位符、调试信息等噪音。
"""
import os
import re
import sys
import collections

sys.stdout.reconfigure(encoding="utf-8", errors="replace")

LOG = r"D:\steam\steamapps\common\Breeders of the Nephelym\OBF\Binaries\Win64\obf_proxy.log"
DICT = r"D:\steam\steamapps\common\Breeders of the Nephelym\OBF\Binaries\Win64\obf_zh_dict.txt"
OUT = r"D:\GAMES\botn_localization_probe\待翻译清单.txt"

NOISE_SUBSTR = (
    "/Script/", "/Game/", "\\", "PCD3D", "Shipping", "Build Version",
    "Failed to find object", "Slate's RHI", "OnlineSubsystem", "SoundConcurrency",
    "True", "False", "None", "Public", "Alchemy", "OBF", " Breeders of the Nephelym",
    "Breeders of the Nephelym", "OnlineEngineInterfaceImpl", "If false",
    "[X]", "Lyrcea", "Class", "Object", "Name", "BoolProperty", "StructProperty",
)

# 有意保留英文的文本（门牌等，字体不支持中文）
INTENTIONAL_EN = {"Milk", "Clothes", "Ranch", "Daily Toy!"}

NOISE_RE = [
    re.compile(r"^\d+$"),
    re.compile(r"^[\d\s/:.+-]+$"),
    re.compile(r"^\{[\d{}\s]+\}$"),
    re.compile(r"^[\x00-\x1f]+$"),
]


def is_noise(s):
    if any(x in s for x in NOISE_SUBSTR):
        return True
    for r in NOISE_RE:
        if r.match(s):
            return True
    if len(s) < 3:
        return True
    # 只保留含空格的英文句子 / 单词（过滤哈希、ID）
    if re.fullmatch(r"[A-Za-z0-9_]+", s) and len(s) < 4:
        return True
    return False


def main():
    if not os.path.exists(LOG):
        print("找不到日志：", LOG)
        return
    min_count = 1
    if "--min" in sys.argv:
        try:
            min_count = int(sys.argv[sys.argv.index("--min") + 1])
        except Exception:
            pass
    show_all = "--all" in sys.argv

    counter = collections.Counter()
    for line in open(LOG, encoding="utf-8", errors="replace"):
        if not line.startswith("STR "):
            continue
        t = line[4:].rstrip("\r\n")
        if not t:
            continue
        # 只保留纯 ASCII（中文说明已经翻译过了）
        if any(ord(c) > 127 for c in t):
            continue
        counter[t] += 1

    items = [(t, c) for t, c in counter.items() if show_all or not is_noise(t)]
    # 已在词典中的（历史日志里的旧记录）不再提示
    known = set()
    if os.path.exists(DICT):
        for line in open(DICT, encoding="utf-8", errors="replace"):
            if "\t" in line:
                known.add(line.split("\t", 1)[0])
    items = [(t, c) for t, c in items if t not in known]
    intentional = [(t, c) for t, c in items if t in INTENTIONAL_EN]
    items = [(t, c) for t, c in items if t not in INTENTIONAL_EN]
    items.sort(key=lambda x: (-x[1], x[0]))

    lines = []
    lines.append(f"未翻译条目：{len(items)} 条（原始唯一串 {len(counter)}）")
    lines.append("=" * 78)
    for t, c in items:
        if c < min_count:
            continue
        lines.append(f"{c:6}  {t}")
    if intentional:
        lines.append("")
        lines.append("以下为有意保留英文（门牌字体不支持中文）：")
        for t, c in intentional:
            lines.append(f"{c:6}  {t}")
    text = "\n".join(lines)

    with open(OUT, "w", encoding="utf-8") as f:
        f.write(text + "\n")
    print(text[:4000])
    print("\n已写入：", OUT)


if __name__ == "__main__":
    main()
