# -*- coding: utf-8 -*-
"""
同步 NPC 最终敲定译名到汉化词典（含台词、名字牌、组合键）。

用法：
    python 同步NPC名字.py            # 预览，不写入
    python 同步NPC名字.py --apply    # 写入词典（自动备份）

数据来源：NPC报表_12列定稿版.xlsx
判定规则：表格「最终敲定」列是 ✅ 时保持原译名；
          填了文字则以该文字为最终名。
"""
import os
import sys
import shutil
import datetime

sys.stdout.reconfigure(encoding="utf-8", errors="replace")

BASE = r"D:\GAMES\botn_localization_probe"
TABLE = os.path.join(BASE, "NPC报表_12列定稿版.xlsx")
GAME_DICT = r"D:\steam\steamapps\common\Breeders of the Nephelym\OBF\Binaries\Win64\obf_zh_dict.txt"
BACKUP_DIR = os.path.join(BASE, "backup_18385")

# 台词里常见的旧简称/别名 -> 定稿名（按需补充）
EXTRA_ALIAS = {
    "安柏梅": "奶牛娘",
    "塞莱丝特": "塞莱斯特",
    "蜂王": "蜂后",
    "阿波法·菲茜": "菲茜",
    "阿波法": "菲茜",
    "酋长塞娜": "塞娜",
}


def load_table():
    import openpyxl
    wb = openpyxl.load_workbook(TABLE)
    ws = wb["NPC报表"]
    rows = []
    for r in ws.iter_rows(min_row=2, values_only=True):
        if not r or not r[0]:
            continue
        rows.append({"en": str(r[0]), "zh": str(r[1] or ""), "final": r[2]})
    return rows


def build_replacements(rows):
    repl = {}
    for r in rows:
        final = str(r["final"] or "").strip()
        if not final or final in ("✅", "待定", "—"):
            continue
        old = r["zh"]
        # 表格译名可能是「名字·职务（种族）」，拆出纯名字
        pure = old.split("·")[0].split("（")[0].strip()
        if pure and pure != final:
            repl[pure] = final
        if old and old != final:
            repl[old] = final
    repl.update(EXTRA_ALIAS)
    # 去掉自映射
    return {k: v for k, v in repl.items() if k != v}


def load_dict():
    e = {}
    with open(GAME_DICT, encoding="utf-8") as f:
        for line in f:
            if "\t" in line:
                k, v = line.rstrip("\n").rstrip("\r").split("\t", 1)
                e[k] = v
    return e


def main():
    apply = "--apply" in sys.argv
    rows = load_table()
    repl = build_replacements(rows)
    print(f"表格 NPC 数：{len(rows)}，需要替换的旧名：{len(repl)}")
    for k, v in sorted(repl.items()):
        print(f"   {k}  ->  {v}")

    e = load_dict()
    hits = {}
    for k, v in list(e.items()):
        nv = v
        for a, b in repl.items():
            if a in nv:
                hits[a] = hits.get(a, 0) + nv.count(a)
                nv = nv.replace(a, b)
        if nv != v:
            e[k] = nv

    if not hits:
        print("\n词典里没有需要替换的旧名，已一致。")
        return
    print("\n命中统计：")
    for k, c in sorted(hits.items(), key=lambda x: -x[1]):
        print(f"   {k}: {c} 处")

    if not apply:
        print("\n（预览模式，未写入。加 --apply 生效）")
        return

    os.makedirs(BACKUP_DIR, exist_ok=True)
    shutil.copy2(GAME_DICT, os.path.join(BACKUP_DIR, "obf_zh_dict.txt"))
    stamp = datetime.datetime.now().strftime("%Y%m%d_%H%M%S")
    shutil.copy2(GAME_DICT, os.path.join(BASE, f"obf_zh_dict_{stamp}.bak"))
    with open(GAME_DICT, "w", encoding="utf-8", newline="") as f:
        for k, v in e.items():
            f.write(k + "\t" + v + "\r\n")
    print(f"\n已写入词典，共 {len(e)} 条（备份已保存）")


if __name__ == "__main__":
    main()
