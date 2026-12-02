# 戦いの途中で目の前に出す「枠」(FrameChoice)の素材を生成するスクリプト(仮素材)
# 使い方: python tools/generate_frame_choice_assets.py  (Projectフォルダで実行する。Pillow が必要)
# 出力先: resource/FrameChoice/
#   frameWhite.png・frameQuad.obj / .mtl : 枠の縁・中の塗りに使う白い板(色はゲーム側で付ける)
#   framePower.png / frameGuard.png / frameRapid.png : 枠の中に出すマークの画像(2Dのスプライトでも使う)
#   framePowerLabel.obj / .mtl など : マークの画像を貼った板
# マークは 攻撃 = 力こぶの腕、防御 = 盾、速さ = 羽の付いたブーツ。
# RPG の状態のアイコンのように、色の付いた塗りに太い暗い縁取りを付け、右下に影・左上に明るい縁を入れて立体的に見せる。
# 板はどれも -1〜1 の正方形で、+Z の側(法線の側)から見たときに画像が正しい向きで見える。
# マークの画像は正方形にし、FrameChoice.h の kLabelAspect(縦 ÷ 横)を 1 にしておく。

from pathlib import Path

from PIL import Image, ImageChops, ImageDraw

OUTPUT_DIR = Path("resource/FrameChoice")

# 白い板の画像・モデルの名前
WHITE_TEXTURE = "frameWhite.png"
WHITE_TEXTURE_SIZE = (16, 16)
WHITE_COLOR = (255, 255, 255, 255)
QUAD_MODEL = "frameQuad"
# マークを貼った板のモデル名に付ける後ろの名前
LABEL_MODEL_SUFFIX = "Label"

# マークの画像の大きさ(ピクセル)と、なめらかな縁にするために大きく描いてから縮める倍率
LABEL_SIZE = 256
SUPERSAMPLE = 4
CANVAS = LABEL_SIZE * SUPERSAMPLE

# 形は画像の真ん中を (0, 0)、幅を 1 とした座標(-0.5〜0.5、下向きが +Y)で決める
# 縁取りの太さ、影・明るい縁の幅(画像の大きさに対する割合)
OUTLINE_WIDTH = 0.022
DETAIL_WIDTH = 0.016
SHADE_WIDTH = 0.035
# 明るい縁は影より細くする(影の幅に対する割合)
LIGHT_RATE = 0.6
# なめらかな形にするとき、指定した点の間を分ける数
CURVE_STEPS = 10
# 縁取り・線の色(暗い焦げ茶)
OUTLINE_COLOR = (52, 34, 28, 255)

# -1〜1 の正方形の板(+Z 向き)
# ゲームの読み込みは X を反転し、UV の上下を反転する。+Z の側から見ると、読み込み後の -X 側が見る人の右になるため、
# 元の座標で +X 側に画像の右(u = 1)を置くと、読み込み後に正しい向きで見える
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


def smooth_closed(points):
    """点を順につないだ閉じた形を、点を通るなめらかな曲線(Catmull-Rom)にする"""
    result = []
    count = len(points)
    for i in range(count):
        p0, p1, p2, p3 = points[(i - 1) % count], points[i], points[(i + 1) % count], points[(i + 2) % count]
        for step in range(CURVE_STEPS):
            t = step / CURVE_STEPS
            t2 = t * t
            t3 = t2 * t
            result.append(tuple(0.5 * (2 * p1[k] + (-p0[k] + p2[k]) * t + (2 * p0[k] - 5 * p1[k] + 4 * p2[k] - p3[k]) * t2 + (-p0[k] + 3 * p1[k] - 3 * p2[k] + p3[k]) * t3) for k in range(2)))
    return result


def to_pixels(points):
    return [((0.5 + x) * CANVAS, (0.5 + y) * CANVAS) for x, y in points]


def shifted(mask, dx, dy):
    result = Image.new("L", mask.size, 0)
    result.paste(mask, (round(dx), round(dy)))
    return result


def draw_part(image, points, colors, smooth=True, outline=OUTLINE_WIDTH, shade=SHADE_WIDTH):
    """1つの部品を、塗り・右下の影・左上の明るい縁・縁取りの順に描く(colors は 塗り・影・明るい縁 の色)"""
    base, shadow, light = colors
    pixels = to_pixels(smooth_closed(points) if smooth else points)
    mask = Image.new("L", image.size, 0)
    ImageDraw.Draw(mask).polygon(pixels, fill=255)
    offset = shade * CANVAS
    # 形を左上へずらしたものを引くと右下の縁だけが、右下へずらしたものを引くと左上の縁だけが残る
    shadow_mask = ImageChops.subtract(mask, shifted(mask, -offset, -offset))
    light_mask = ImageChops.subtract(mask, shifted(mask, offset * LIGHT_RATE, offset * LIGHT_RATE))
    image.paste(Image.new("RGBA", image.size, base), (0, 0), mask)
    image.paste(Image.new("RGBA", image.size, shadow), (0, 0), shadow_mask)
    image.paste(Image.new("RGBA", image.size, light), (0, 0), light_mask)
    ImageDraw.Draw(image).line(pixels + [pixels[0]], fill=OUTLINE_COLOR, width=round(outline * CANVAS), joint="curve")


def draw_line(image, points, width=DETAIL_WIDTH, color=OUTLINE_COLOR):
    ImageDraw.Draw(image).line(to_pixels(points), fill=color, width=round(width * CANVAS), joint="curve")


# 攻撃: 力こぶの腕(左に握りこぶしを上げ、右へ二の腕と力こぶ)
SKIN = ((236, 158, 96, 255), (200, 112, 66, 255), (255, 206, 156, 255))
ARM = [(0.46, 0.38), (0.1, 0.42), (-0.22, 0.38), (-0.35, 0.25), (-0.36, 0.05), (-0.33, -0.16), (-0.15, -0.16),
       (-0.15, 0.02), (-0.08, 0.1), (0.0, -0.07), (0.15, -0.17), (0.32, -0.13), (0.43, 0.0), (0.46, 0.14)]
FIST = [(-0.38, -0.2), (-0.41, -0.35), (-0.33, -0.47), (-0.15, -0.47), (-0.07, -0.39), (-0.08, -0.22), (-0.16, -0.14), (-0.32, -0.14)]
FIST_OUTLINE_WIDTH = 0.02
FINGER_LINE_WIDTH = 0.014
FINGER_LINES_Y = (-0.38, -0.3, -0.22)
FINGER_LINE_X = (-0.08, -0.2)
THUMB_LINE = [(-0.34, -0.42), (-0.22, -0.4), (-0.18, -0.33)]
BICEP_LINE = [(-0.07, 0.08), (0.04, 0.2), (0.16, 0.22)]
BICEP_SHINE = [(0.12, -0.08), (0.24, -0.09)]
BICEP_SHINE_WIDTH = 0.02


def draw_arm(image):
    draw_part(image, ARM, SKIN)
    draw_part(image, FIST, SKIN, outline=FIST_OUTLINE_WIDTH)
    for y in FINGER_LINES_Y:
        draw_line(image, [(FINGER_LINE_X[0], y), (FINGER_LINE_X[1], y)], FINGER_LINE_WIDTH)
    draw_line(image, THUMB_LINE, FINGER_LINE_WIDTH)
    draw_line(image, BICEP_LINE)
    draw_line(image, BICEP_SHINE, BICEP_SHINE_WIDTH, SKIN[2])


# 防御: 金の縁取りの盾(真ん中にひし形の飾り)
RIM = ((236, 190, 84, 255), (190, 140, 52, 255), (255, 226, 150, 255))
STEEL = ((110, 152, 214, 255), (72, 108, 172, 255), (170, 202, 245, 255))
# 外側(縁)と内側(鉄の板)の 横幅の半分・上端・肩の高さ・下の先端
SHIELD_OUTER = (0.4, -0.44, 0.02, 0.47)
SHIELD_INNER = (0.29, -0.33, 0.0, 0.33)
# 上の辺の真ん中のへこみ、下の丸みの位置(下の先端の高さに対する割合)と横幅(横幅の半分に対する割合)
SHIELD_TOP_DIP = 0.04
SHIELD_CURVE_HEIGHT_RATE = 0.62
SHIELD_CURVE_WIDTH_RATE = 0.75
SHIELD_INNER_OUTLINE_WIDTH = 0.016
GEM = [(0.0, -0.17), (0.11, -0.02), (0.0, 0.13), (-0.11, -0.02)]
GEM_OUTLINE_WIDTH = 0.014
GEM_SHADE_WIDTH = 0.02


def shield_points(half_width, top, side, tip):
    return [(-half_width, top), (0.0, top + SHIELD_TOP_DIP), (half_width, top), (half_width, side),
            (half_width * SHIELD_CURVE_WIDTH_RATE, tip * SHIELD_CURVE_HEIGHT_RATE), (0.0, tip),
            (-half_width * SHIELD_CURVE_WIDTH_RATE, tip * SHIELD_CURVE_HEIGHT_RATE), (-half_width, side)]


def draw_shield(image):
    draw_part(image, shield_points(*SHIELD_OUTER), RIM)
    draw_part(image, shield_points(*SHIELD_INNER), STEEL, outline=SHIELD_INNER_OUTLINE_WIDTH)
    draw_part(image, GEM, RIM, smooth=False, outline=GEM_OUTLINE_WIDTH, shade=GEM_SHADE_WIDTH)


# 速さ: 羽の付いたブーツ(つま先を右へ向け、足首に羽、後ろに勢いの線)
LEATHER = ((176, 108, 62, 255), (134, 76, 40, 255), (214, 152, 100, 255))
CUFF = ((134, 76, 40, 255), (110, 60, 30, 255), (176, 108, 62, 255))
SOLE = ((90, 62, 50, 255), (60, 40, 34, 255), (120, 90, 76, 255))
FEATHER = ((246, 244, 232, 255), (196, 196, 194, 255), (255, 255, 255, 255))
BOOT = [(-0.18, -0.3), (0.08, -0.32), (0.1, 0.02), (0.3, 0.1), (0.45, 0.2), (0.45, 0.32), (0.37, 0.37),
        (-0.18, 0.37), (-0.25, 0.27), (-0.22, -0.1)]
BOOT_CUFF = [(-0.21, -0.37), (0.11, -0.39), (0.12, -0.26), (-0.21, -0.24)]
BOOT_SOLE = [(-0.23, 0.29), (0.43, 0.29), (0.46, 0.33), (0.4, 0.42), (-0.21, 0.42)]
BOOT_PART_OUTLINE_WIDTH = 0.018
CUFF_SHADE_WIDTH = 0.02
SOLE_SHADE_WIDTH = 0.015
WING = [(0.04, -0.14), (-0.1, -0.3), (-0.28, -0.4), (-0.46, -0.43), (-0.36, -0.33), (-0.49, -0.28), (-0.37, -0.2),
        (-0.47, -0.12), (-0.33, -0.06), (-0.36, 0.02), (-0.16, 0.0), (0.04, -0.02)]
WING_OUTLINE_WIDTH = 0.018
# 羽の筋(根元から各羽の先へ)
WING_ROOT = (-0.02, -0.08)
WING_TIPS = ((-0.4, -0.36), (-0.4, -0.2), (-0.3, -0.04))
WING_LINE_WIDTH = 0.01
# 勢いの線の高さと左右の端
SPEED_LINES_Y = (0.12, 0.22, 0.32)
SPEED_LINE_X = (-0.5, -0.32)
SPEED_LINE_WIDTH = 0.018


def draw_boot(image):
    for y in SPEED_LINES_Y:
        draw_line(image, [(SPEED_LINE_X[0], y), (SPEED_LINE_X[1], y)], SPEED_LINE_WIDTH)
    draw_part(image, BOOT, LEATHER)
    draw_part(image, BOOT_CUFF, CUFF, smooth=False, outline=BOOT_PART_OUTLINE_WIDTH, shade=CUFF_SHADE_WIDTH)
    draw_part(image, BOOT_SOLE, SOLE, smooth=False, outline=BOOT_PART_OUTLINE_WIDTH, shade=SOLE_SHADE_WIDTH)
    draw_part(image, WING, FEATHER, outline=WING_OUTLINE_WIDTH)
    for tip in WING_TIPS:
        draw_line(image, [WING_ROOT, tip], WING_LINE_WIDTH)


# マークの画像の名前と描き方(FrameKind の並びと同じ順)
ICONS = [
    ("framePower", draw_arm),
    ("frameGuard", draw_shield),
    ("frameRapid", draw_boot),
]


def generate_icon(name, draw_icon):
    image = Image.new("RGBA", (CANVAS, CANVAS), (0, 0, 0, 0))
    draw_icon(image)
    image = image.resize((LABEL_SIZE, LABEL_SIZE), Image.LANCZOS)
    image.save(OUTPUT_DIR / f"{name}.png")
    print(f"生成しました: {OUTPUT_DIR / name}.png")


def main():
    OUTPUT_DIR.mkdir(parents=True, exist_ok=True)
    Image.new("RGBA", WHITE_TEXTURE_SIZE, WHITE_COLOR).save(OUTPUT_DIR / WHITE_TEXTURE)
    write_quad(QUAD_MODEL, WHITE_TEXTURE)
    for name, draw_icon in ICONS:
        generate_icon(name, draw_icon)
        write_quad(name + LABEL_MODEL_SUFFIX, f"{name}.png")


if __name__ == "__main__":
    main()
