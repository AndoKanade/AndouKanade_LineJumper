# 戦いの途中で目の前に出す「枠」(FrameChoice)の中に出す、枠の名前の画像を生成するスクリプト(仮素材)
# 使い方: python tools/generate_frame_choice_assets.py  (Projectフォルダで実行する。Pillow が必要)
# 出力先: resource/UI/frameChoice/framePower.png / frameGuard.png / frameRapid.png
# 枠の色はゲーム側でスプライトの色として付けるため、文字は白にして、どの色の枠の上でも読めるよう暗い縁取りを付ける。
# 画像の大きさ(512 × 160)は FrameChoice.h の kLabelAspect と合わせる。

from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

OUTPUT_DIR = Path("resource/UI/frameChoice")
FONT_PATH = Path("resource/fonts/MochiyPopPOne-Regular.ttf")

# 書き出すファイル名・大きく出す名前・下に小さく添える英語の名前(FrameKind の並びと同じ順)
LABELS = [
    ("framePower.png", "攻撃", "POWER"),
    ("frameGuard.png", "防御", "GUARD"),
    ("frameRapid.png", "速さ", "RAPID"),
]

# 画像の大きさ(ピクセル)
IMAGE_SIZE = (512, 160)
# 文字の大きさと、文字の中心の高さ(画像の高さに対する割合)
MAIN_FONT_SIZE = 84
SUB_FONT_SIZE = 32
MAIN_CENTER_RATE = 0.4
SUB_CENTER_RATE = 0.84
# 縁取りの太さ
MAIN_STROKE_WIDTH = 6
SUB_STROKE_WIDTH = 4

# 色(RGBA)
TEXT_COLOR = (255, 255, 255, 255)
STROKE_COLOR = (16, 22, 34, 255)


def generate_label(file_name, main_text, sub_text):
    width, height = IMAGE_SIZE
    image = Image.new("RGBA", IMAGE_SIZE, (0, 0, 0, 0))
    draw = ImageDraw.Draw(image)
    main_font = ImageFont.truetype(str(FONT_PATH), MAIN_FONT_SIZE)
    sub_font = ImageFont.truetype(str(FONT_PATH), SUB_FONT_SIZE)
    draw.text((width / 2, height * MAIN_CENTER_RATE), main_text, font=main_font, fill=TEXT_COLOR, anchor="mm", stroke_width=MAIN_STROKE_WIDTH, stroke_fill=STROKE_COLOR)
    draw.text((width / 2, height * SUB_CENTER_RATE), sub_text, font=sub_font, fill=TEXT_COLOR, anchor="mm", stroke_width=SUB_STROKE_WIDTH, stroke_fill=STROKE_COLOR)
    image.save(OUTPUT_DIR / file_name)
    print(f"生成しました: {OUTPUT_DIR / file_name}")


def main():
    OUTPUT_DIR.mkdir(parents=True, exist_ok=True)
    for file_name, main_text, sub_text in LABELS:
        generate_label(file_name, main_text, sub_text)


if __name__ == "__main__":
    main()
