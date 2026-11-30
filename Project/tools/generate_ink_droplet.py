# インクのしぶきに使う、しずく形のモデルを生成するスクリプト
# 使い方: python tools/generate_ink_droplet.py  (Projectフォルダで実行する)
# 出力先: resource/InkDroplet/inkDroplet.obj と inkDroplet.mtl
# InkEffectManager のしぶき(Droplet)で使う。
# 前は球(resource/SmoothSphere)を飛ぶ向きへ伸ばしていたが、両端が丸いため粒に見えていた。
# ここでは前(+Z)を丸い頭、後ろ(-Z)をとがった尾にして、飛び散る液体のしずくに見えるようにする。
# 頭は半径 1 の半球にし、前の球と同じ大きさに見えるようにする(InkEffectManager の大きさの値をそのまま使える)。
# 原点は頭の中心に置き、尾は原点から後ろへ伸ばす(粒の位置が頭になり、尾が後ろに引かれて見える)。
# 頂点の並びと面の張り方は tools/generate_smooth_sphere.ps1 の球と同じにし、法線は頂点ごとに持たせて光の当たり方をなめらかにする。
# テクスチャは球と同じ白一色の画像(resource/SmoothSphere/white.png)を同じフォルダへ写して使う。

import math
import os
import shutil

OUTPUT_DIR = "resource/InkDroplet"
OBJ_NAME = "inkDroplet.obj"
MTL_NAME = "inkDroplet.mtl"
MATERIAL_NAME = "InkDroplet"
TEXTURE_SOURCE = "resource/SmoothSphere/white.png"
TEXTURE_NAME = "white.png"

# 頭の半径(前の球と同じ 1)
HEAD_RADIUS = 1.0
# 尾の長さ(頭の中心から尾の先まで)
TAIL_LENGTH = 1.6
# 回りの分割数と、頭・尾それぞれの縦の分割数(しぶきは画面の中で小さいため、これだけあれば角ばって見えない)
LONGITUDE_DIVISION = 24
HEAD_DIVISION = 8
TAIL_DIVISION = 12
# 小数の桁数
DECIMALS = 6


def make_profile():
    """軸方向の位置・軸からの距離・法線(軸から離れる向きの成分、軸方向の成分)を、頭の先から尾の先へ順に並べる"""
    rows = []
    # 頭: 半径 1 の半球(頭の先から、頭と尾の境目の輪まで)
    for i in range(HEAD_DIVISION + 1):
        theta = (math.pi / 2.0) * i / HEAD_DIVISION
        radial = math.sin(theta)
        axial = math.cos(theta)
        rows.append((axial * HEAD_RADIUS, radial * HEAD_RADIUS, radial, axial))
    # 尾: 境目の輪から、だんだん細くなって先でとがる(境目では頭と同じ向きの面になり、つなぎ目が見えない)
    # 軸からの距離は cos(s * pi / 2) で細くし、軸方向は s に比例して後ろへ伸ばす(s: 0 が境目、1 が尾の先)
    for i in range(1, TAIL_DIVISION + 1):
        s = i / TAIL_DIVISION
        radius = HEAD_RADIUS * math.cos(s * math.pi / 2.0)
        axial = -TAIL_LENGTH * s
        # 輪郭の接線(軸からの距離の変化, 軸方向の変化)を90度回して、外を向く法線にする
        radius_slope = -HEAD_RADIUS * (math.pi / 2.0) * math.sin(s * math.pi / 2.0)
        axial_slope = -TAIL_LENGTH
        normal_radial = -axial_slope
        normal_axial = radius_slope
        length = math.hypot(normal_radial, normal_axial)
        rows.append((axial, radius, normal_radial / length, normal_axial / length))
    return rows


def to_model_space(x, y, z):
    """球と同じ作り(軸が +Y)で作った座標を、X軸回りに回して軸を +Z にする(面の表裏は変わらない)"""
    return (x, -z, y)


def format_values(values):
    return " ".join(f"{v:.{DECIMALS}f}" for v in values)


def main():
    rows = make_profile()
    positions = []
    texcoords = []
    normals = []
    for row_index, (axial, radius, normal_radial, normal_axial) in enumerate(rows):
        for longitude_index in range(LONGITUDE_DIVISION + 1):
            phi = 2.0 * math.pi * longitude_index / LONGITUDE_DIVISION
            positions.append(to_model_space(radius * math.cos(phi), axial, radius * math.sin(phi)))
            normals.append(to_model_space(normal_radial * math.cos(phi), normal_axial, normal_radial * math.sin(phi)))
            texcoords.append((longitude_index / LONGITUDE_DIVISION, 1.0 - row_index / (len(rows) - 1)))

    # obj の番号は 1 から数える
    def vertex_index(row_index, longitude_index):
        return row_index * (LONGITUDE_DIVISION + 1) + longitude_index + 1

    def format_face(indices):
        return "f " + " ".join(f"{i}/{i}/{i}" for i in indices)

    # 隣り合う輪の間を三角形でつなぐ(頭の先と尾の先は1点に集まり面積の無い三角形になるため、1つだけにする)
    faces = []
    for row_index in range(len(rows) - 1):
        for longitude_index in range(LONGITUDE_DIVISION):
            top_left = vertex_index(row_index, longitude_index)
            top_right = vertex_index(row_index, longitude_index + 1)
            bottom_left = vertex_index(row_index + 1, longitude_index)
            bottom_right = vertex_index(row_index + 1, longitude_index + 1)
            if row_index != 0:
                faces.append(format_face((top_left, top_right, bottom_left)))
            if row_index != len(rows) - 2:
                faces.append(format_face((top_right, bottom_right, bottom_left)))

    obj_lines = [
        "# tools/generate_ink_droplet.py で生成",
        f"mtllib {MTL_NAME}",
        f"o {MATERIAL_NAME}",
    ]
    obj_lines += ["v " + format_values(p) for p in positions]
    obj_lines += ["vt " + format_values(t) for t in texcoords]
    obj_lines += ["vn " + format_values(n) for n in normals]
    obj_lines += [f"usemtl {MATERIAL_NAME}", "s 1"]
    obj_lines += faces

    mtl_lines = [
        "# tools/generate_ink_droplet.py で生成",
        f"newmtl {MATERIAL_NAME}",
        "Ka 1.000000 1.000000 1.000000",
        "Kd 1.000000 1.000000 1.000000",
        "Ks 0.000000 0.000000 0.000000",
        "d 1.000000",
        "illum 1",
        f"map_Kd {TEXTURE_NAME}",
    ]

    os.makedirs(OUTPUT_DIR, exist_ok=True)
    # BOM なしの UTF-8・改行は LF で書き出す(モデルの読み込みで先頭の BOM を文字として読まないようにする)
    with open(os.path.join(OUTPUT_DIR, OBJ_NAME), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(obj_lines) + "\n")
    with open(os.path.join(OUTPUT_DIR, MTL_NAME), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(mtl_lines) + "\n")
    shutil.copyfile(TEXTURE_SOURCE, os.path.join(OUTPUT_DIR, TEXTURE_NAME))

    print(f"{OUTPUT_DIR}/{OBJ_NAME} : 頂点 {len(positions)}、三角形 {len(faces)}")


if __name__ == "__main__":
    main()
