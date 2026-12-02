# 枠を選んだとき・敵に力が付いたときに画面を横切るカットインと、力が付いている間の画面の角の飾りの画像を生成するスクリプト(仮素材)
# 使い方: python tools/generate_frame_cutin_assets.py  (Projectフォルダで実行する。Pillow が必要)
# 出力先: resource/FrameChoice/
#   cutInBand.png   : 画面を斜めに横切る帯。黒い地に白い線と網点(白い所はゲーム側で枠の色を掛けて色を付ける)
#   cutInCorner.png : 力が付いている間に画面の四隅に出す、とがった角の飾り(左上の向き。白い塗りに黒い縁取り。白い所に枠の色を掛ける)
#   cutInTextPower.png / cutInTextGuard.png / cutInTextRapid.png : プレイヤーが選んだ枠の文字(色は焼き込み済み)
#   cutInTextEnemy.png : 敵に力が付いたときの文字(色は焼き込み済み)
# 黒・白・枠の色の3色で、斜めにとがった形・傾けた太い文字にして、勢いのある見た目にする。
# FrameCutIn.h の画像の大きさ(kBandSize など)の縦横比は、ここで決めた画像の大きさに合わせる。

import random
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter, ImageFont

OUTPUT_DIR = Path("resource/FrameChoice")
FONT_PATH = Path("resource/fonts/MochiyPopPOne-Regular.ttf")

WHITE = (255, 255, 255, 255)
BLACK = (12, 12, 16, 255)
TRANSPARENT = (0, 0, 0, 0)

# 帯の大きさ(ピクセル)と、平行四辺形にするために上の辺を右へずらす量
BAND_SIZE = (2400, 280)
BAND_SLANT = 140
# 帯の上下に入れる白い線(帯の上端・下端からの位置と太さ)
BAND_TOP_LINE = (26, 16)
BAND_BOTTOM_LINE = (238, 6)
# 帯の中を流れる速さの線の数・長さの範囲・太さの範囲・濃さ(白の割合)
SPEED_LINE_COUNT = 70
SPEED_LINE_LENGTH = (120, 520)
SPEED_LINE_WIDTH = (2, 6)
SPEED_LINE_ALPHA = (40, 110)
# 帯の右端に入れる網点(右へ行くほど大きくなる点)の範囲と、点の間隔・最大の半径
HALFTONE_START_RATE = 0.72
HALFTONE_SPACING = 22
HALFTONE_MAX_RADIUS = 9

# 角の飾りの大きさ(ピクセル)・縁取りの太さ
CORNER_SIZE = 256
CORNER_OUTLINE = 10
# 角の飾りの形(左上の角。とがった L 字に、斜めに切り欠いた先端を付ける)
CORNER_POINTS = [(8, 8), (240, 8), (200, 52), (64, 52), (52, 64), (52, 200), (8, 240)]

# 文字の画像の大きさ・文字の大きさ・縁取り・傾き・影のずらし量
TEXT_SIZE = (1400, 260)
MAIN_FONT_SIZE = 132
SUB_FONT_SIZE = 40
MAIN_OUTLINE = 12
SUB_OUTLINE = 6
TEXT_SHEAR = 0.22
SHADOW_OFFSET = (14, 12)
# 大きい文字・小さい文字の上端の位置(画像の上からのピクセル)
MAIN_TEXT_TOP = 18
SUB_TEXT_TOP = 186
# 小さい文字を大きい文字の左端から右へずらす量
SUB_TEXT_INDENT = 60

# 枠の色(FrameKind::kColors と同じ色)と、敵のインクの色(ゴールの的の文字と同じピンク)
POWER_COLOR = (255, 82, 82, 255)
GUARD_COLOR = (82, 158, 255, 255)
RAPID_COLOR = (255, 214, 51, 255)
ENEMY_COLOR = (255, 92, 168, 255)

# 書き出す文字(ファイル名・大きい文字・小さい文字・影の色)
TEXTS = [
    ("cutInTextPower.png", "ATTACK UP!", "与えるダメージが増える", POWER_COLOR),
    ("cutInTextGuard.png", "GUARD UP!", "受けるダメージが減る", GUARD_COLOR),
    ("cutInTextRapid.png", "SPEED UP!", "連射が速くなる", RAPID_COLOR),
    ("cutInTextEnemy.png", "ENEMY BOOST!", "選ばなかった力が 敵に付いた", ENEMY_COLOR),
]

# 毎回同じ絵になるよう、速さの線の乱数の種を決めておく
RANDOM_SEED = 7


def generate_band():
    """黒い平行四辺形の帯に、白い線・速さの線・網点を入れた画像を書き出す"""
    width, height = BAND_SIZE
    image = Image.new("RGBA", BAND_SIZE, TRANSPARENT)
    mask = Image.new("L", BAND_SIZE, 0)
    ImageDraw.Draw(mask).polygon([(BAND_SLANT, 0), (width, 0), (width - BAND_SLANT, height), (0, height)], fill=255)

    content = Image.new("RGBA", BAND_SIZE, BLACK)
    draw = ImageDraw.Draw(content)
    rng = random.Random(RANDOM_SEED)
    for _ in range(SPEED_LINE_COUNT):
        y = rng.randint(BAND_TOP_LINE[0] + BAND_TOP_LINE[1] + 8, BAND_BOTTOM_LINE[0] - 8)
        x = rng.randint(0, width)
        length = rng.randint(*SPEED_LINE_LENGTH)
        line_width = rng.randint(*SPEED_LINE_WIDTH)
        alpha = rng.randint(*SPEED_LINE_ALPHA)
        draw.line([(x, y), (x + length, y)], fill=(255, 255, 255, alpha), width=line_width)
    # 速さの線は黒い地に半透明で重ねる
    content = Image.alpha_composite(Image.new("RGBA", BAND_SIZE, BLACK), content)
    draw = ImageDraw.Draw(content)

    # 右端の網点(右へ行くほど点を大きくする)
    start_x = int(width * HALFTONE_START_RATE)
    for x in range(start_x, width, HALFTONE_SPACING):
        rate = (x - start_x) / (width - start_x)
        radius = HALFTONE_MAX_RADIUS * rate
        for y in range(BAND_TOP_LINE[0] + BAND_TOP_LINE[1] + HALFTONE_SPACING // 2, BAND_BOTTOM_LINE[0], HALFTONE_SPACING):
            draw.ellipse([x - radius, y - radius, x + radius, y + radius], fill=WHITE)

    # 上下の白い線
    draw.rectangle([0, BAND_TOP_LINE[0], width, BAND_TOP_LINE[0] + BAND_TOP_LINE[1]], fill=WHITE)
    draw.rectangle([0, BAND_BOTTOM_LINE[0], width, BAND_BOTTOM_LINE[0] + BAND_BOTTOM_LINE[1]], fill=WHITE)

    image.paste(content, (0, 0), mask)
    image.save(OUTPUT_DIR / "cutInBand.png")
    print(f"生成しました: {OUTPUT_DIR / 'cutInBand.png'}")


def generate_corner():
    """白い塗りに黒い縁取りの、とがった角の飾り(左上の向き)を書き出す"""
    image = Image.new("RGBA", (CORNER_SIZE, CORNER_SIZE), TRANSPARENT)
    ImageDraw.Draw(image).polygon(CORNER_POINTS, fill=WHITE, outline=BLACK, width=CORNER_OUTLINE)
    image.save(OUTPUT_DIR / "cutInCorner.png")
    print(f"生成しました: {OUTPUT_DIR / 'cutInCorner.png'}")


def draw_sheared_text(file_name, main_text, sub_text, shadow_color):
    """白い太い文字に黒い縁取りと色の影を付け、右へ傾けた文字の画像を書き出す"""
    width, height = TEXT_SIZE
    main_font = ImageFont.truetype(str(FONT_PATH), MAIN_FONT_SIZE)
    sub_font = ImageFont.truetype(str(FONT_PATH), SUB_FONT_SIZE)

    def text_layer(fill, stroke_fill, offset):
        layer = Image.new("RGBA", TEXT_SIZE, TRANSPARENT)
        draw = ImageDraw.Draw(layer)
        main_width = draw.textlength(main_text, font=main_font)
        left = (width - main_width) / 2
        draw.text((left + offset[0], MAIN_TEXT_TOP + offset[1]), main_text, font=main_font, fill=fill, stroke_width=MAIN_OUTLINE, stroke_fill=stroke_fill)
        draw.text((left + SUB_TEXT_INDENT + offset[0], SUB_TEXT_TOP + offset[1]), sub_text, font=sub_font, fill=fill, stroke_width=SUB_OUTLINE, stroke_fill=stroke_fill)
        return layer

    # 色の影を右下へずらして置き、その上に白い文字と黒い縁取りを重ねる
    image = Image.alpha_composite(text_layer(shadow_color, shadow_color, SHADOW_OFFSET), text_layer(WHITE, BLACK, (0, 0)))
    # 斜体のように右へ傾ける
    image = image.transform(TEXT_SIZE, Image.AFFINE, (1, TEXT_SHEAR, -TEXT_SHEAR * height / 2, 0, 1, 0), resample=Image.BICUBIC)
    image.save(OUTPUT_DIR / file_name)
    print(f"生成しました: {OUTPUT_DIR / file_name}")


def main():
    OUTPUT_DIR.mkdir(parents=True, exist_ok=True)
    generate_band()
    generate_corner()
    for file_name, main_text, sub_text, shadow_color in TEXTS:
        draw_sheared_text(file_name, main_text, sub_text, shadow_color)


if __name__ == "__main__":
    main()
