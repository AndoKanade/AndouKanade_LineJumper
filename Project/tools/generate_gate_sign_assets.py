# スタート台のゲートの上に立てる看板と、次に遊ぶとよいゲートに出す「NEXT!」の素材を生成するスクリプト(仮素材)
# 使い方: python tools/generate_gate_sign_assets.py  (Projectフォルダで実行する。Pillow が必要)
# 出力先: resource/StartPlatform/
#   gateSign1.png〜gateSign4.png・gateSign1.obj / .mtl〜 : ゲートの看板(STAGE 1〜3・FINAL)の画像と、それを貼った板
#   gateNext.png・gateNext.obj / .mtl : 次に遊ぶとよいゲートの看板の上で跳ねさせる「NEXT!」の画像と、それを貼った板
# 看板は濃い紺の板に白い文字で、縁の色を通路の壁(StartPlatform.h の kBarrierColors)と同じステージごとの色にし、
# どの壁がどのステージのものかを看板と見比べて分かるようにする。最後のステージは赤みのある色にする。
# 板はどれも -1〜1 の正方形で、+Z の側(法線の側)から見たときに画像が正しい向きで見える(ゲームの側で画像の縦横比に合わせて伸ばす)。
# 看板の画像の縦横比は StartPlatform.h の kGateSignAspect、「NEXT!」は kNextMarkAspect と合わせておく。

from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

OUTPUT_DIR = Path("resource/StartPlatform")
# 文字に使うフォント(リポジトリに入っている丸みのある日本語フォント)
FONT_PATH = Path("resource/fonts/MochiyPopPOne-Regular.ttf")

# なめらかな縁にするために大きく描いてから縮める倍率
SUPERSAMPLE = 2

# 看板の画像の大きさ(ピクセル。横 4 : 縦 1)
SIGN_SIZE = (1024, 256)
# 看板の板の外側の余白・角の丸み・縁の太さ(ピクセル)
SIGN_MARGIN = 8
SIGN_CORNER_RADIUS = 56
SIGN_BORDER_WIDTH = 18
# 看板の文字の大きさと縁取りの太さ
SIGN_FONT_SIZE = 150
SIGN_OUTLINE_WIDTH = 10

# 「NEXT!」の画像の大きさ(ピクセル。横 2 : 縦 1)
NEXT_SIZE = (512, 256)
# 「NEXT!」の文字の大きさ・縁取りの太さ・中心の高さ(画像の高さに対する割合)・右へ傾ける量(斜体)
NEXT_FONT_SIZE = 108
NEXT_OUTLINE_WIDTH = 12
NEXT_TEXT_CENTER_RATE = 0.38
NEXT_SHEAR = 0.15
# 文字の下に置く、下向きの三角(看板を指す)の幅・高さ・上端の高さ(画像の大きさに対する割合)と縁取りの太さ
NEXT_ARROW_WIDTH_RATE = 0.18
NEXT_ARROW_HEIGHT_RATE = 0.2
NEXT_ARROW_TOP_RATE = 0.74
NEXT_ARROW_OUTLINE_WIDTH = 10

# 色(0〜255)
PANEL_COLOR = (24, 34, 48, 255)
TEXT_COLOR = (255, 255, 255, 255)
DARK_NAVY = (20, 34, 48, 255)
# 「NEXT!」はインクの黄色にして目を引く
NEXT_COLOR = (255, 221, 0, 255)

# 看板の文字と縁の色(並びはステージの番号と同じ。ステージ1〜3は通路の壁の色)
SIGNS = [
    ("gateSign1", "STAGE 1", (255, 128, 38, 255)),
    ("gateSign2", "STAGE 2", (51, 191, 255, 255)),
    ("gateSign3", "STAGE 3", (166, 89, 255, 255)),
    ("gateSign4", "FINAL", (255, 70, 100, 255)),
]
NEXT_NAME = "gateNext"

# -1〜1 の正方形の板(+Z 向き)
# ゲームの読み込みは X を反転し、UV の上下を反転する。+Z の側から見ると、読み込み後の -X 側が見る人の右になるため、
# 元の座標で +X 側に画像の右(u = 1)を置くと、読み込み後に正しい向きで見える
QUAD_OBJ = """# スタート台のゲートの看板の板(tools/generate_gate_sign_assets.py で生成)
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

QUAD_MTL = """# スタート台のゲートの看板のマテリアル(tools/generate_gate_sign_assets.py で生成)
newmtl {name}
Kd 1.0 1.0 1.0
map_Kd {texture}
"""


def write_quad(name):
    """画像を貼った板のモデルとマテリアルを書き出す"""
    (OUTPUT_DIR / f"{name}.obj").write_text(QUAD_OBJ.format(mtl=f"{name}.mtl", name=name), encoding="utf-8")
    (OUTPUT_DIR / f"{name}.mtl").write_text(QUAD_MTL.format(name=name, texture=f"{name}.png"), encoding="utf-8")


def draw_centered_text(layer, text, font, center_y, fill, outline_width):
    """文字を左右の中央、高さ center_y に縁取り付きで描く"""
    draw = ImageDraw.Draw(layer)
    box = draw.textbbox((0, 0), text, font=font, stroke_width=outline_width)
    origin = ((layer.width - (box[2] - box[0])) / 2 - box[0], center_y - (box[3] - box[1]) / 2 - box[1])
    draw.text(origin, text, font=font, fill=fill, stroke_width=outline_width, stroke_fill=DARK_NAVY)


def save(image, size, name):
    """大きく描いた画像を縮めて保存し、板のモデルも書き出す"""
    image = image.resize(size, Image.LANCZOS)
    path = OUTPUT_DIR / f"{name}.png"
    image.save(path)
    write_quad(name)
    print(f"生成しました: {path}")


def generate_sign(name, text, accent_color):
    """濃い紺の角の丸い板に、ステージの色の縁と白い文字を描いた看板の画像を作る"""
    width, height = SIGN_SIZE[0] * SUPERSAMPLE, SIGN_SIZE[1] * SUPERSAMPLE
    image = Image.new("RGBA", (width, height), (0, 0, 0, 0))
    draw = ImageDraw.Draw(image)
    margin = SIGN_MARGIN * SUPERSAMPLE
    draw.rounded_rectangle(
        (margin, margin, width - margin, height - margin),
        radius=SIGN_CORNER_RADIUS * SUPERSAMPLE,
        fill=PANEL_COLOR,
        outline=accent_color,
        width=SIGN_BORDER_WIDTH * SUPERSAMPLE,
    )
    font = ImageFont.truetype(str(FONT_PATH), SIGN_FONT_SIZE * SUPERSAMPLE)
    draw_centered_text(image, text, font, height / 2, TEXT_COLOR, SIGN_OUTLINE_WIDTH * SUPERSAMPLE)
    save(image, SIGN_SIZE, name)


def generate_next():
    """斜体の黄色い「NEXT!」と、その下で看板を指す下向きの三角を描いた画像を作る"""
    width, height = NEXT_SIZE[0] * SUPERSAMPLE, NEXT_SIZE[1] * SUPERSAMPLE
    center_y = height * NEXT_TEXT_CENTER_RATE

    # 文字は右へ傾けて勢いを出す(傾けた後も高さ center_y の位置が左右にずれないようにする)
    text_layer = Image.new("RGBA", (width, height), (0, 0, 0, 0))
    font = ImageFont.truetype(str(FONT_PATH), NEXT_FONT_SIZE * SUPERSAMPLE)
    draw_centered_text(text_layer, "NEXT!", font, center_y, NEXT_COLOR, NEXT_OUTLINE_WIDTH * SUPERSAMPLE)
    text_layer = text_layer.transform((width, height), Image.AFFINE, (1, NEXT_SHEAR, -NEXT_SHEAR * center_y, 0, 1, 0), resample=Image.BICUBIC)

    # 下向きの三角は縁取りを付けて、文字と同じ色にする
    arrow_half_width = width * NEXT_ARROW_WIDTH_RATE / 2
    arrow_top = height * NEXT_ARROW_TOP_RATE
    arrow_bottom = arrow_top + height * NEXT_ARROW_HEIGHT_RATE
    arrow = [(width / 2 - arrow_half_width, arrow_top), (width / 2 + arrow_half_width, arrow_top), (width / 2, arrow_bottom)]
    arrow_layer = Image.new("RGBA", (width, height), (0, 0, 0, 0))
    ImageDraw.Draw(arrow_layer).polygon(arrow, fill=NEXT_COLOR, outline=DARK_NAVY, width=NEXT_ARROW_OUTLINE_WIDTH * SUPERSAMPLE)

    save(Image.alpha_composite(arrow_layer, text_layer), NEXT_SIZE, NEXT_NAME)


def main():
    OUTPUT_DIR.mkdir(parents=True, exist_ok=True)
    for name, text, accent_color in SIGNS:
        generate_sign(name, text, accent_color)
    generate_next()


if __name__ == "__main__":
    main()
