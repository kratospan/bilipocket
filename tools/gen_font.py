#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
gen_font.py —— 从源码里扫描用到的字符，用系统中文字体渲染成点阵图集 romfs/font.bin

容器格式（与 source/gfx.c 的 font_load 对齐）：
  magic  : "FNT1"
  u32[4] : count, cell_w(48), cell_h(52), bitmap_offset
  记录   : count × { u32 codepoint; u16 adv; u16 pad }   ← 按 codepoint 升序，供二分查找
  位图   : count × cell_w × cell_h 灰度（0..255），每字一格，左对齐
"""
import os, re, struct, sys
from PIL import Image, ImageDraw, ImageFont

CELL_W, CELL_H = 48, 52
ADV_WIDE = 48     # 中日韩等全角
ADV_HALF = 32     # 半角 ASCII（32/48 宽度，接近窄体数字的比例）

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "source")
OUT = os.path.join(ROOT, "romfs", "font.bin")

CANDIDATES = [
    ("/System/Library/Fonts/PingFang.ttc", 0),
    ("/System/Library/Fonts/Hiragino Sans GB.ttc", 0),
    ("/System/Library/Fonts/STHeiti Medium.ttc", 0),
    ("C:/Windows/Fonts/msyh.ttc", 0),
    ("/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc", 0),
]


def pick_font():
    for path, idx in CANDIDATES:
        if os.path.exists(path):
            try:
                big = ImageFont.truetype(path, 46, index=idx)
                small = ImageFont.truetype(path, 42, index=idx)
                return path, idx, big, small
            except Exception:
                continue
    raise SystemExit("找不到可用的中文字体")


def collect_chars():
    chars = set(chr(c) for c in range(32, 127))
    for name in os.listdir(SRC):
        if not name.endswith((".c", ".h")):
            continue
        with open(os.path.join(SRC, name), "r", encoding="utf-8") as f:
            text = f.read()
        # 只取字符串字面量里的字符，避免把注释里的字也塞进来
        for lit in re.findall(r'"([^"\n]*)"', text):
            for ch in lit:
                chars.add(ch)
    chars = {c for c in chars if c.isprintable() and c not in "\r\n\t"}
    return sorted(chars, key=ord)


def render(ch, font_big, font_small):
    half = ord(ch) < 128
    adv = ADV_HALF if half else ADV_WIDE
    font = font_small if half else font_big
    cell = Image.new("L", (CELL_W, CELL_H), 0)
    img = Image.new("L", (CELL_W * 3, CELL_H * 2), 0)
    d = ImageDraw.Draw(img)
    d.text((CELL_W, 44), ch, font=font, fill=255)   # 左基线：x 留白，基线 y=20
    bbox = img.getbbox()
    if not bbox:
        return cell, adv
    glyph = img.crop(bbox)
    w, h = glyph.size
    maxw, maxh = adv, CELL_H - 2
    if w > maxw or h > maxh:
        s = min(maxw / w, maxh / h)
        glyph = glyph.resize((max(1, int(w * s)), max(1, int(h * s))), Image.LANCZOS)
        w, h = glyph.size
    x = (adv - w) // 2
    # 保持每个字相对基线的原始位置（直接用裁剪时的 y），这样「一」不会掉到
    # 基线下面、逗号句号也不会浮到半空；只做一次常量微调避免贴边。
    y = bbox[1] - 1
    if x < 0: x = 0
    if y < 0: y = 0
    if y + h > CELL_H: y = CELL_H - h
    cell.paste(glyph, (x, y))
    return cell, adv


def main():
    path, idx, font_big, font_small = pick_font()
    chars = collect_chars()
    print(f"字体: {path} (index {idx})")
    print(f"字符数: {len(chars)}")

    records, bitmaps = [], bytearray()
    for ch in chars:
        cell, adv = render(ch, font_big, font_small)
        records.append((ord(ch), adv))
        bitmaps += cell.tobytes()

    bmp_off = 4 + 16 + len(records) * 8
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, "wb") as f:
        f.write(b"FNT1")
        f.write(struct.pack("<4I", len(records), CELL_W, CELL_H, bmp_off))
        for cp, adv in records:
            f.write(struct.pack("<IHH", cp, adv, 0))
        f.write(bytes(bitmaps))

    print(f"写入 {OUT}  ({os.path.getsize(OUT)/1024:.1f} KB)")


if __name__ == "__main__":
    main()
