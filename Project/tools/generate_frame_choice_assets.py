# 戦いの途中で目の前に出す「枠」(FrameChoice)の素材を生成するスクリプト(仮素材)
# 使い方: python tools/generate_frame_choice_assets.py  (Projectフォルダで実行する。Pillow が必要)
# 出力先: resource/FrameChoice/
#   frameWhite.png・frameQuad.obj / .mtl : 枠の縁・中の塗りに使う白い板(色はゲーム側で付ける)
#   framePower.png / frameGuard.png / frameRapid.png : 枠の中に出す名前の画像(2Dのスプライトでも使う)
#   framePowerLabel.obj / .mtl など : 名前の画像を貼った板
# 板はどれも -1〜1 の正方形で、+Z の側(法線の側)から見たときに画像が正しい向きで読める。
# 名前の画像の大きさ(512 × 160)は FrameChoice.h の kLabelAspect と合わせる。

from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

OUTPUT_DIR = Path("resource/FrameChoice")
FONT_PATH = Path("resource/fonts/MochiyPopPOne-Regular.ttf")

# 白い板の画像・モデルの名前
WHITE_TEXTURE = "frameWhite.png"
WHITE_TEXTURE_SIZE = (16, 16)
QUAD_MODEL = "frameQuad"

# 名前の画像・モデルの名前と、大きく出す名前・下に小さく添える英語の名前(FrameKind の並びと同じ順)
LABELS = [
    ("framePower", "攻撃", "POWER"),
    ("frameGuard", "防御", "GUARD"),
    ("frameRapid", "速さ", "RAPID"),
]
# 名前を貼った板のモデル名に付ける後ろの名前
LABEL_MODEL_SUFFIX = "Label"

# 名前の画像の大きさ(ピクセル)
LABEL_SIZE = (512, 160)
# 文字の大きさと、文字の中心の高さ(画像の高さに対する割合)
MAIN_FONT_SIZE = 84
SUB_FONT_SIZE = 32
MAIN_CENTER_RATE = 0.4
SUB_CENTER_RATE = 0.84
# 縁取りの太さ
MAIN_STROKE_WIDTH = 6
SUB_STROKE_WIDTH = 4

# 色(RGBA)。枠の色はゲーム側で付けるため、文字は白にして、どの色の枠の上でも読めるよう暗い縁取りを付ける
TEXT_COLOR = (255, 255, 255, 255)
STROKE_COLOR = (16, 22, 34, 255)
WHITE_COLOR = (255, 255, 255, 255)

# -1〜1 の正方形の板(+Z 向き)。頂点ごとに 位置・UV を持つ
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


def generate_label(file_name, main_text, sub_text):
    width, height = LABEL_SIZE
    image = Image.new("RGBA", LABEL_SIZE, (0, 0, 0, 0))
    draw = ImageDraw.Draw(image)
    main_font = ImageFont.truetype(str(FONT_PATH), MAIN_FONT_SIZE)
    sub_font = ImageFont.truetype(str(FONT_PATH), SUB_FONT_SIZE)
    draw.text((width / 2, height * MAIN_CENTER_RATE), main_text, font=main_font, fill=TEXT_COLOR, anchor="mm", stroke_width=MAIN_STROKE_WIDTH, stroke_fill=STROKE_COLOR)
    draw.text((width / 2, height * SUB_CENTER_RATE), sub_text, font=sub_font, fill=TEXT_COLOR, anchor="mm", stroke_width=SUB_STROKE_WIDTH, stroke_fill=STROKE_COLOR)
    image.save(OUTPUT_DIR / file_name)
    print(f"生成しました: {OUTPUT_DIR / file_name}")


def main():
    OUTPUT_DIR.mkdir(parents=True, exist_ok=True)
    Image.new("RGBA", WHITE_TEXTURE_SIZE, WHITE_COLOR).save(OUTPUT_DIR / WHITE_TEXTURE)
    write_quad(QUAD_MODEL, WHITE_TEXTURE)
    for name, main_text, sub_text in LABELS:
        texture = f"{name}.png"
        generate_label(texture, main_text, sub_text)
        write_quad(name + LABEL_MODEL_SUFFIX, texture)


if __name__ == "__main__":
    main()
