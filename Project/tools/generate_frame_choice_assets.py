# 戦いの途中で目の前に出す「枠」(FrameChoice)の素材を生成するスクリプト(仮素材)
# 使い方: python tools/generate_frame_choice_assets.py  (Projectフォルダで実行する。Pillow が必要)
# 出力先: resource/FrameChoice/
#   frameWhite.png・frameQuad.obj / .mtl : 枠の縁・中の塗りに使う白い板(色はゲーム側で付ける)
#   framePower.png / frameGuard.png / frameRapid.png : 枠の中に出すマークの画像(2Dのスプライトでも使う)
#   framePowerLabel.obj / .mtl など : マークの画像を貼った板
# マークは 攻撃 = 剣、防御 = 盾、速さ = 稲妻。文字を読まなくても一目で分かるよう、マークを大きく、英語の名前を下に小さく添える。
# 板はどれも -1〜1 の正方形で、+Z の側(法線の側)から見たときに画像が正しい向きで読める。
# マークの画像は正方形にし、FrameChoice.h の kLabelAspect(縦 ÷ 横)を 1 にしておく。

import math
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

OUTPUT_DIR = Path("resource/FrameChoice")
FONT_PATH = Path("resource/fonts/MochiyPopPOne-Regular.ttf")

# 白い板の画像・モデルの名前
WHITE_TEXTURE = "frameWhite.png"
WHITE_TEXTURE_SIZE = (16, 16)
QUAD_MODEL = "frameQuad"

# マークの画像・モデルの名前と、下に添える英語の名前(FrameKind の並びと同じ順)
LABELS = [
    ("framePower", "POWER"),
    ("frameGuard", "GUARD"),
    ("frameRapid", "RAPID"),
]
# マークを貼った板のモデル名に付ける後ろの名前
LABEL_MODEL_SUFFIX = "Label"

# マークの画像の大きさ(ピクセル)と、なめらかな縁にするために大きく描いてから縮める倍率
LABEL_SIZE = 256
SUPERSAMPLE = 4
# マークを描く範囲の中心の高さと大きさ(画像の大きさに対する割合)
ICON_CENTER_Y_RATE = 0.42
ICON_SIZE_RATE = 0.7
# 英語の名前の文字の大きさ・中心の高さ(画像の大きさに対する割合)・縁取りの太さ
NAME_FONT_RATE = 0.13
NAME_CENTER_Y_RATE = 0.89
NAME_STROKE_RATE = 0.02
# マークの縁取りの太さ(画像の大きさに対する割合)
ICON_STROKE_RATE = 0.03

# 色(RGBA)。枠の色はゲーム側で付けるため、マークと文字は白にして、どの色の枠の上でも見えるよう暗い縁取りを付ける
FILL_COLOR = (255, 255, 255, 255)
STROKE_COLOR = (16, 22, 34, 255)
WHITE_COLOR = (255, 255, 255, 255)

# -1〜1 の正方形の板(+Z 向き)
# ゲームの読み込みは X を反転し、UV の上下を反転する。+Z の側から見ると、読み込み後の -X 側が見る人の右になるため、
# 元の座標で +X 側に画像の右(u = 1)を置くと、読み込み後に正しい向きで読める
QUAD_OBJ = """# 枠の板(tools/generate_frame_choice_assets.py で生成)
mtllib {mtl}
o {name}
v -1.0 -1.0 0.0
v 1.0 -1.0 0.0
v -1.0 1.0 0.0
v 1.0 1.0 0.0
vt 0.0 0.0
vt 1.0 0.0
vt 0.0 1.0
vt 1.0 1.0
vn 0.0 0.0 1.0
usemtl {name}
s off
f 2/2/1 3/3/1 1/1/1
f 2/2/1 4/4/1 3/3/1
"""

QUAD_MTL = """# 枠の板のマテリアル(tools/generate_frame_choice_assets.py で生成)
newmtl {name}
Kd 1.0 1.0 1.0
map_Kd {texture}
"""


def write_quad(name, texture):
    (OUTPUT_DIR / f"{name}.obj").write_text(QUAD_OBJ.format(mtl=f"{name}.mtl", name=name), encoding="utf-8")
    (OUTPUT_DIR / f"{name}.mtl").write_text(QUAD_MTL.format(name=name, texture=texture), encoding="utf-8")
    print(f"生成しました: {OUTPUT_DIR / name}.obj")


def transform(points, center, size, angle=0.0):
    """-0.5〜0.5 の範囲で決めた点を、角度だけ回して、中心と大きさに合わせた画像の座標にする"""
    cos_a = math.cos(angle)
    sin_a = math.sin(angle)
    return [(center[0] + (x * cos_a - y * sin_a) * size, center[1] + (x * sin_a + y * cos_a) * size) for x, y in points]


def draw_shape(draw, points, stroke):
    draw.polygon(points, fill=FILL_COLOR, outline=STROKE_COLOR, width=stroke)


# 剣(刃先を右上へ向けて斜めに置く)。-0.5〜0.5 の範囲で、上を刃先にして決める
SWORD_ANGLE = math.radians(45.0)
SWORD_BLADE = [(0.0, -0.52), (0.1, -0.38), (0.1, 0.12), (-0.1, 0.12), (-0.1, -0.38)]
SWORD_GUARD = [(-0.25, 0.1), (0.25, 0.1), (0.25, 0.22), (-0.25, 0.22)]
SWORD_GRIP = [(-0.065, 0.2), (0.065, 0.2), (0.065, 0.4), (-0.065, 0.4)]
SWORD_POMMEL_CENTER = (0.0, 0.45)
SWORD_POMMEL_RADIUS = 0.08


def draw_sword(draw, center, size, stroke):
    draw_shape(draw, transform(SWORD_GRIP, center, size, SWORD_ANGLE), stroke)
    draw_shape(draw, transform(SWORD_BLADE, center, size, SWORD_ANGLE), stroke)
    draw_shape(draw, transform(SWORD_GUARD, center, size, SWORD_ANGLE), stroke)
    pommel = transform([SWORD_POMMEL_CENTER], center, size, SWORD_ANGLE)[0]
    radius = SWORD_POMMEL_RADIUS * size
    draw.ellipse((pommel[0] - radius, pommel[1] - radius, pommel[0] + radius, pommel[1] + radius), fill=FILL_COLOR, outline=STROKE_COLOR, width=stroke)


# 盾(上が平らで、下が尖った形)。下半分の丸みは曲線を細かい点に分けて作る
SHIELD_TOP = -0.45
SHIELD_HALF_WIDTH = 0.38
SHIELD_SIDE_BOTTOM = 0.05
SHIELD_TIP = 0.48
SHIELD_CURVE_STEPS = 16
# 盾の内側に入れる縁取り線の、外形に対する大きさと線の太さ(縁取りの太さに対する割合)
SHIELD_INNER_SCALE = 0.72
SHIELD_INNER_STROKE_RATE = 0.8
# 内側の縁取り線を下へずらす量(盾は下が尖っていて、縮めると上の余白が狭く見えるため)
SHIELD_INNER_OFFSET_Y = 0.03


def shield_outline(half_width, top, side_bottom, tip):
    points = [(-half_width, top), (half_width, top), (half_width, side_bottom)]
    # 右の肩から下の先端へ、外にふくらむ曲線で下ろす(2次ベジエ曲線)
    control = (half_width, tip - (tip - side_bottom) * 0.25)
    for i in range(1, SHIELD_CURVE_STEPS + 1):
        t = i / SHIELD_CURVE_STEPS
        x = (1 - t) ** 2 * half_width + 2 * (1 - t) * t * control[0] + t ** 2 * 0.0
        y = (1 - t) ** 2 * side_bottom + 2 * (1 - t) * t * control[1] + t ** 2 * tip
        points.append((x, y))
    # 左側は右側を左右反転して戻る
    right_curve = points[3:]
    for x, y in reversed(right_curve[:-1]):
        points.append((-x, y))
    points.append((-half_width, side_bottom))
    return points


def draw_shield(draw, center, size, stroke):
    draw_shape(draw, transform(shield_outline(SHIELD_HALF_WIDTH, SHIELD_TOP, SHIELD_SIDE_BOTTOM, SHIELD_TIP), center, size), stroke)
    # 内側にひと回り小さい縁取り線を入れて、盾らしく見せる
    inner_center = (center[0], center[1] + size * SHIELD_INNER_OFFSET_Y)
    inner = transform(shield_outline(SHIELD_HALF_WIDTH, SHIELD_TOP, SHIELD_SIDE_BOTTOM, SHIELD_TIP), inner_center, size * SHIELD_INNER_SCALE)
    inner.append(inner[0])
    draw.line(inner, fill=STROKE_COLOR, width=round(stroke * SHIELD_INNER_STROKE_RATE), joint="curve")


# 稲妻(右上から左下へ折れ曲がって落ちる形)
BOLT = [(0.12, -0.5), (0.3, -0.5), (0.1, -0.08), (0.3, -0.08), (-0.2, 0.5), (-0.06, 0.04), (-0.26, 0.04)]


def draw_bolt(draw, center, size, stroke):
    draw_shape(draw, transform(BOLT, center, size), stroke)


ICON_DRAWERS = {
    "framePower": draw_sword,
    "frameGuard": draw_shield,
    "frameRapid": draw_bolt,
}


def generate_label(name, english_name):
    size = LABEL_SIZE * SUPERSAMPLE
    image = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    draw = ImageDraw.Draw(image)

    icon_stroke = round(size * ICON_STROKE_RATE)
    ICON_DRAWERS[name](draw, (size / 2, size * ICON_CENTER_Y_RATE), size * ICON_SIZE_RATE, icon_stroke)

    font = ImageFont.truetype(str(FONT_PATH), round(size * NAME_FONT_RATE))
    draw.text((size / 2, size * NAME_CENTER_Y_RATE), english_name, font=font, fill=FILL_COLOR, anchor="mm", stroke_width=round(size * NAME_STROKE_RATE), stroke_fill=STROKE_COLOR)

    image = image.resize((LABEL_SIZE, LABEL_SIZE), Image.LANCZOS)
    image.save(OUTPUT_DIR / f"{name}.png")
    print(f"生成しました: {OUTPUT_DIR / name}.png")


def main():
    OUTPUT_DIR.mkdir(parents=True, exist_ok=True)
    Image.new("RGBA", WHITE_TEXTURE_SIZE, WHITE_COLOR).save(OUTPUT_DIR / WHITE_TEXTURE)
    write_quad(QUAD_MODEL, WHITE_TEXTURE)
    for name, english_name in LABELS:
        generate_label(name, english_name)
        write_quad(name + LABEL_MODEL_SUFFIX, f"{name}.png")


if __name__ == "__main__":
    main()
