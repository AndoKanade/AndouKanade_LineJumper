# 弾が当たった瞬間にレティクルへ重ねて出す「×」のヒットマーカーの画像を生成するスクリプト(仮素材)
# 使い方: python tools/generate_hit_marker.py  (Projectフォルダで実行する。Pillow が必要)
# 出力先: resource/Reticle/hitMarker.png
# 真ん中を空けた斜めの短い線4本を、白に濃い紺の縁取りで描く(当てただけのときは白、倒したときは赤の色を掛けて使う)。

from pathlib import Path

from PIL import Image, ImageDraw

OUTPUT_PATH = Path("resource/Reticle/hitMarker.png")

# 書き出す画像の一辺のピクセル数と、なめらかに描くために大きく描いてから縮める倍率
IMAGE_SIZE = 128
SUPERSAMPLE = 4
# 線の内側の端・外側の端の、真ん中からの距離(画像の一辺の半分に対する割合)
# 内側を空けて、レティクルの中心ドットを隠さないようにする
STROKE_INNER_RATE = 0.36
STROKE_OUTER_RATE = 0.86
# 線の太さと、縁取りの太さ(画像の一辺に対する割合)
STROKE_WIDTH_RATE = 0.075
OUTLINE_RATE = 0.035

# 色(RGBA)。本体は白にして、ゲームの側で色を掛けて使う
STROKE_COLOR = (255, 255, 255, 255)
OUTLINE_COLOR = (16, 28, 52, 255)

# 斜めの4方向(右上・右下・左下・左上。45度の向きの単位ベクトルの成分の符号)
DIAGONALS = [(1, -1), (1, 1), (-1, 1), (-1, -1)]
# 45度の向きの単位ベクトルの成分の大きさ(1/√2)
DIAGONAL_COMPONENT = 0.70710678


def stroke_points(size, sign_x, sign_y, inner_rate, outer_rate):
    """真ん中から斜めの向きへ伸びる線の、内側の端と外側の端の座標を求める"""
    center = size / 2
    half = size / 2
    inner = half * inner_rate * DIAGONAL_COMPONENT
    outer = half * outer_rate * DIAGONAL_COMPONENT
    return [(center + sign_x * inner, center + sign_y * inner), (center + sign_x * outer, center + sign_y * outer)]


def draw_strokes(draw, size, width, color):
    """4本の線を、端を丸くして描く"""
    for sign_x, sign_y in DIAGONALS:
        points = stroke_points(size, sign_x, sign_y, STROKE_INNER_RATE, STROKE_OUTER_RATE)
        draw.line(points, fill=color, width=int(width))
        # 線の端を丸くし、短い線でもとがって見えないようにする
        radius = width / 2
        for x, y in points:
            draw.ellipse([x - radius, y - radius, x + radius, y + radius], fill=color)


def generate_hit_marker():
    size = IMAGE_SIZE * SUPERSAMPLE
    image = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    draw = ImageDraw.Draw(image)
    # 縁取りは線を太くして描き、その上に本体を描く
    draw_strokes(draw, size, size * (STROKE_WIDTH_RATE + OUTLINE_RATE * 2), OUTLINE_COLOR)
    draw_strokes(draw, size, size * STROKE_WIDTH_RATE, STROKE_COLOR)
    image = image.resize((IMAGE_SIZE, IMAGE_SIZE), Image.LANCZOS)
    OUTPUT_PATH.parent.mkdir(parents=True, exist_ok=True)
    image.save(OUTPUT_PATH)
    print(f"生成しました: {OUTPUT_PATH}")


if __name__ == "__main__":
    generate_hit_marker()
