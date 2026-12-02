# 枠を選んだとき・敵に力が付いたときに画面を横切るカットインと、力が付いている間の画面の枠・残り時間の札の画像を生成するスクリプト(仮素材)
# 使い方: python tools/generate_frame_cutin_assets.py  (Projectフォルダで実行する。Pillow が必要)
# 出力先: resource/FrameChoice/
#   cutInBand.png   : 画面を斜めに横切る帯。黒い地に白い線と網点(白い所はゲーム側で枠の色を掛けて色を付ける)
#   powerFrame.png  : 力が付いている間に画面のまわりに出す枠(画面と同じ大きさ。内側をぎざぎざに切った縁・四隅の黒いくさび・網点。白い所に枠の色を掛ける)
#   powerTag.png    : 力が付いている間に画面の左下に出す、残り時間の札(黒い平行四辺形に白い線とゲージの溝。白い所に枠の色を掛ける)
#   cutInTextPower.png / cutInTextGuard.png / cutInTextRapid.png : プレイヤーが選んだ枠の文字(色は焼き込み済み)
#   cutInTextEnemyPower.png / cutInTextEnemyGuard.png / cutInTextEnemyRapid.png : 敵に1つの力が付いたときの文字(色は焼き込み済み)
#   cutInTextEnemy.png : 敵に2つ以上の力が付いたときの文字(色は焼き込み済み)
# 文字はぱっと見て分かるよう、大きい日本語にし、下に何が起きたかの小さい説明を付ける。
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

# 画面の枠の大きさ(ピクセル。画面と同じ)と、なめらかな縁にするために大きく描いてから縮める倍率
FRAME_SIZE = (1600, 900)
FRAME_SUPERSAMPLE = 2
# 縁の内側の線を、辺に沿ってこの長さの範囲ずつ区切り、区切りごとに縁の太さを変えて段を付ける(段の境目は斜めに切る)
FRAME_SEGMENT_LENGTH = (90, 220)
FRAME_INSETS = (14, 22, 30, 18, 38, 24)
FRAME_STEP_SLANT = 22
# 縁の内側の線の黒い縁取りの太さ
FRAME_OUTLINE = 5
# 四隅の黒いくさびの大きさと、くさびの斜めの辺に沿って入れる色の線の位置(くさびの大きさに対する割合)と太さ
WEDGE_SIZE = 230
WEDGE_STRIPE_RATE = 0.78
WEDGE_STRIPE_WIDTH = 10
# 四隅から内側へ広がる網点の範囲・点の間隔・最大の半径
FRAME_HALFTONE_RADIUS = 330
FRAME_HALFTONE_SPACING = 20
FRAME_HALFTONE_MAX_DOT = 6

# 残り時間の札の大きさ・平行四辺形のずれ・上の白い線の太さ・左端の白い三角の大きさ
TAG_SIZE = (560, 130)
TAG_SLANT = 40
TAG_TOP_LINE = 7
TAG_ACCENT_SIZE = 46
# ゲージの溝の位置と大きさ(左上 x, y, 幅, 高さ。FrameChoice.h の kTagGaugeSlot と同じ値にする)と、溝の色
TAG_GAUGE_SLOT = (166, 72, 340, 26)
TAG_GAUGE_SLOT_COLOR = (70, 70, 70, 255)

# 文字の画像の大きさ・文字の大きさ・縁取り・傾き・影のずらし量
TEXT_SIZE = (1600, 260)
MAIN_FONT_SIZE = 128
SUB_FONT_SIZE = 46
MAIN_OUTLINE = 12
SUB_OUTLINE = 6
TEXT_SHEAR = 0.16
SHADOW_OFFSET = (14, 12)
# 大きい文字・小さい文字の上端の位置(画像の上からのピクセル)
MAIN_TEXT_TOP = 18
SUB_TEXT_TOP = 182
# 小さい文字を大きい文字の左端から右へずらす量
SUB_TEXT_INDENT = 60

# 枠の色(FrameKind::kColors と同じ色)と、敵のインクの色(ゴールの的の文字と同じピンク)
POWER_COLOR = (255, 82, 82, 255)
GUARD_COLOR = (82, 158, 255, 255)
RAPID_COLOR = (255, 214, 51, 255)
ENEMY_COLOR = (255, 92, 168, 255)

# 書き出す文字(ファイル名・大きい文字・小さい文字・影の色)
TEXTS = [
    ("cutInTextPower.png", "攻撃アップ!", "与えるダメージが増える", POWER_COLOR),
    ("cutInTextGuard.png", "防御アップ!", "受けるダメージが減る", GUARD_COLOR),
    ("cutInTextRapid.png", "スピードアップ!", "連射が速くなる", RAPID_COLOR),
    ("cutInTextEnemyPower.png", "敵が 攻撃アップ!", "選ばなかった力が 敵に付いた", ENEMY_COLOR),
    ("cutInTextEnemyGuard.png", "敵が 防御アップ!", "選ばなかった力が 敵に付いた", ENEMY_COLOR),
    ("cutInTextEnemyRapid.png", "敵が スピードアップ!", "選ばなかった力が 敵に付いた", ENEMY_COLOR),
    ("cutInTextEnemy.png", "敵が パワーアップ!", "選ばなかった力が 敵に付いた", ENEMY_COLOR),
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


def frame_inner_contour(width, height, rng):
    """画面の枠の内側の線(左上から時計回り)を、辺ごとに段を付けた点の並びで返す"""
    points = []

    def edge(length, to_point):
        # 辺に沿って区切りごとに太さを変え、境目は斜めに切る(to_point は辺に沿った位置と太さから座標を返す)
        position = 0
        inset = rng.choice(FRAME_INSETS)
        while position < length:
            segment = rng.randint(*FRAME_SEGMENT_LENGTH)
            end = min(position + segment, length)
            points.append(to_point(position, inset))
            points.append(to_point(max(end - FRAME_STEP_SLANT, position), inset))
            position = end
            inset = rng.choice(FRAME_INSETS)

    edge(width, lambda p, i: (p, i))
    edge(height, lambda p, i: (width - i, p))
    edge(width, lambda p, i: (width - p, height - i))
    edge(height, lambda p, i: (i, height - p))
    return points


def generate_power_frame():
    """画面のまわりの枠(内側を段々に切った白い縁・四隅の黒いくさび・網点)を書き出す"""
    scale = FRAME_SUPERSAMPLE
    width, height = FRAME_SIZE[0] * scale, FRAME_SIZE[1] * scale
    rng = random.Random(RANDOM_SEED)
    contour = [(x * scale, y * scale) for x, y in frame_inner_contour(*FRAME_SIZE, rng)]

    image = Image.new("RGBA", (width, height), TRANSPARENT)
    draw = ImageDraw.Draw(image)

    # 四隅から内側へ広がる網点(四隅に近いほど点を大きくする)
    corners = [(0, 0), (width, 0), (0, height), (width, height)]
    radius_limit = FRAME_HALFTONE_RADIUS * scale
    spacing = FRAME_HALFTONE_SPACING * scale
    for y in range(0, height, spacing):
        for x in range(0, width, spacing):
            distance = min(((x - cx) ** 2 + (y - cy) ** 2) ** 0.5 for cx, cy in corners)
            if distance < radius_limit:
                dot = FRAME_HALFTONE_MAX_DOT * scale * (1.0 - distance / radius_limit)
                draw.ellipse([x - dot, y - dot, x + dot, y + dot], fill=WHITE)

    # 白い縁: 画面全体を白で塗り、内側の線の中だけを透明に戻す(内側の線には黒い縁取りを付ける)
    band = Image.new("RGBA", (width, height), WHITE)
    hole = Image.new("L", (width, height), 255)
    ImageDraw.Draw(hole).polygon(contour, fill=0)
    image.paste(band, (0, 0), hole)
    draw = ImageDraw.Draw(image)
    draw.line(contour + [contour[0]], fill=BLACK, width=FRAME_OUTLINE * scale, joint="curve")

    # 四隅の黒いくさびと、斜めの辺に沿った色の線
    wedge = WEDGE_SIZE * scale
    stripe = wedge * WEDGE_STRIPE_RATE
    for sx, sy in [(1, 1), (-1, 1), (1, -1), (-1, -1)]:
        ox = 0 if sx > 0 else width
        oy = 0 if sy > 0 else height
        draw.polygon([(ox, oy), (ox + sx * wedge, oy), (ox, oy + sy * wedge)], fill=BLACK)
        draw.line([(ox + sx * stripe, oy), (ox, oy + sy * stripe)], fill=WHITE, width=WEDGE_STRIPE_WIDTH * scale)

    image = image.resize(FRAME_SIZE, Image.LANCZOS)
    image.save(OUTPUT_DIR / "powerFrame.png")
    print(f"生成しました: {OUTPUT_DIR / 'powerFrame.png'}")


def generate_power_tag():
    """黒い平行四辺形に白い線・白い三角・ゲージの溝を入れた、残り時間の札を書き出す"""
    width, height = TAG_SIZE
    image = Image.new("RGBA", TAG_SIZE, TRANSPARENT)
    draw = ImageDraw.Draw(image)
    draw.polygon([(TAG_SLANT, 0), (width, 0), (width - TAG_SLANT, height), (0, height)], fill=BLACK)
    draw.polygon([(TAG_SLANT, 0), (width, 0), (width - TAG_TOP_LINE * TAG_SLANT / height, TAG_TOP_LINE), (TAG_SLANT - TAG_TOP_LINE * TAG_SLANT / height, TAG_TOP_LINE)], fill=WHITE)
    draw.polygon([(TAG_SLANT, 0), (TAG_SLANT + TAG_ACCENT_SIZE, 0), (TAG_SLANT - TAG_ACCENT_SIZE * TAG_SLANT / height, TAG_ACCENT_SIZE)], fill=WHITE)
    x, y, slot_width, slot_height = TAG_GAUGE_SLOT
    draw.rectangle([x, y, x + slot_width, y + slot_height], fill=TAG_GAUGE_SLOT_COLOR)
    image.save(OUTPUT_DIR / "powerTag.png")
    print(f"生成しました: {OUTPUT_DIR / 'powerTag.png'}")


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
    generate_power_frame()
    generate_power_tag()
    for file_name, main_text, sub_text, shadow_color in TEXTS:
        draw_sheared_text(file_name, main_text, sub_text, shadow_color)


if __name__ == "__main__":
    main()
