#pragma once

#include "MyMath.h"

/// <summary>
/// 戦いの途中で目の前に出す「枠」の種類
/// プレイヤーが撃って選んだ枠の力はプレイヤーに、選ばなかった枠の力は敵に付く。
/// レールの制御点(Rail Editor の Frame Left / Frame Right)に番号で保存するため、並びを変えるときは保存済みのレールも合わせて直す。
/// </summary>
namespace FrameKind{
	enum Kind{
		Power, // 攻撃: 持ち主の与えるダメージが増える
		Guard, // 防御: 持ち主の受けるダメージが減る
		Rapid, // 速さ: プレイヤーは連射が速くなり、敵は動き・攻撃が速くなる
		Count
	};

	// 制御点に「枠を出さない」として保存する番号
	inline constexpr int kNone = -1;

	// 種類ごとの名前(Rail Editor の選択欄に出す)
	inline constexpr const char* kNames[Count] = {"Power", "Guard", "Rapid"};

	// 種類ごとの色(枠の縁・画面の色づけに使う)
	inline constexpr Engine::Vector4 kColors[Count] = {
		{1.0f, 0.32f, 0.32f, 1.0f}, // 攻撃は赤
		{0.32f, 0.62f, 1.0f, 1.0f}, // 防御は青
		{1.0f, 0.84f, 0.2f, 1.0f}   // 速さは黄
	};

	// 種類ごとの、枠の中に出すマーク(攻撃 = 剣、防御 = 盾、速さ = 稲妻)の画像と、その画像を貼った板のモデル(tools/generate_frame_choice_assets.py で生成する)
	inline constexpr const char* kLabelTextures[Count] = {
		"resource/FrameChoice/framePower.png",
		"resource/FrameChoice/frameGuard.png",
		"resource/FrameChoice/frameRapid.png"
	};
	inline constexpr const char* kLabelModels[Count] = {
		"FrameChoice/framePowerLabel.obj",
		"FrameChoice/frameGuardLabel.obj",
		"FrameChoice/frameRapidLabel.obj"
	};

	// 番号が種類として正しいか(-1 などの「枠を出さない」番号は false)
	inline bool IsValid(int kind){
		return kind >= 0 && kind < Count;
	}
}
