#pragma once

#include "MyMath.h"
#include <memory>

// 前方宣言
namespace Engine{
	class Sprite;
	class SpriteCommon;
}

/// <summary>
/// 画面中央固定のレティクル(照準)
/// 外枠(常時表示)と中心ドット(狙えているときに赤く強調表示)の2枚構成。
/// 弾が当たった瞬間は、中心のまわりに「×」のヒットマーカーを弾むように出して消す(倒したときは赤く大きく、長めに出す)。
/// </summary>
class Reticle{
public:
	Reticle();
	~Reticle();

	// スプライトの生成
	void Initialize(Engine::SpriteCommon* spriteCommon);

	/// <summary>
	/// 更新処理(画面中央固定なので位置は変わらないが、内部行列更新のため毎フレーム呼ぶ)
	/// </summary>
	/// <param name="deltaTime">経過時間(秒。ヒットマーカーを消していくのに使う)</param>
	void Update(float deltaTime);

	// 的を狙えているかどうかを設定する(狙えているときは中心ドットを赤くする)
	void SetAiming(bool isAiming);

	/// <summary>
	/// 弾が当たったことを知らせ、ヒットマーカーを出す
	/// 倒したときのマーカーを出している間は、当てただけのマーカーで上書きしない(倒した手応えを消さない)
	/// </summary>
	/// <param name="isKill">何かを倒したか(倒したときは赤く大きく、長めに出す)</param>
	void NotifyHit(bool isKill);

	// 描画処理(スプライト共通の描画前処理も含む)
	void Draw();

private:
	Engine::SpriteCommon* spriteCommon_ = nullptr;

	// 外枠(常時表示)
	std::unique_ptr<Engine::Sprite> outlineSprite_;
	// 中心ドット(狙えているときに色を変える)
	std::unique_ptr<Engine::Sprite> centerSprite_;
	// 弾が当たったときに出す「×」のヒットマーカー
	std::unique_ptr<Engine::Sprite> hitMarkerSprite_;

	// ヒットマーカーの大きさ・色を、出し始めてからの経過時間に合わせる
	// (レティクルの Update() は弾の当たり判定より先に呼ばれるため、当たった瞬間にも呼んで、そのフレームから新しい見た目で出す)
	void UpdateHitMarkerSprite();

	// ヒットマーカーを出し始めてからの経過時間(秒)と、倒したときのマーカーか
	// 経過時間が出す時間を超えたら出していない
	float hitMarkerTimer_ = kKillMarkerDuration;
	bool isKillMarker_ = false;

	// スプライトの大きさ(ピクセル)
	static constexpr Engine::Vector2 kSize = {48.0f, 48.0f};
	// 中心を基準点にするためのアンカー
	static constexpr Engine::Vector2 kCenterAnchor = {0.5f, 0.5f};
	// 画面中央の位置を求めるための係数(画面サイズの半分)
	static constexpr float kScreenCenterRate = 0.5f;
	// 狙えているときの中心ドットの色(赤)
	static constexpr Engine::Vector4 kAimingColor = {1.0f, 0.2f, 0.2f, 1.0f};
	// 狙えていないときの中心ドットの色(白)
	static constexpr Engine::Vector4 kNormalColor = {1.0f, 1.0f, 1.0f, 1.0f};

	// ヒットマーカーの大きさ(ピクセル。当てただけのとき・倒したとき)
	static constexpr float kHitMarkerSize = 56.0f;
	static constexpr float kKillMarkerSize = 72.0f;
	// ヒットマーカーを出す時間(秒。当てただけのとき・倒したとき)
	static constexpr float kHitMarkerDuration = 0.2f;
	static constexpr float kKillMarkerDuration = 0.4f;
	// 出た瞬間に大きくする割合(1 + この値の倍率から元の大きさへ縮んで、ぱっと弾けたように見せる)
	static constexpr float kMarkerPopScale = 0.5f;
	// 出す時間のうち、薄くし始める割合(ここまではくっきり出す)
	static constexpr float kMarkerFadeStartRate = 0.4f;
	// ヒットマーカーの色(当てただけのときは白、倒したときは赤)
	static constexpr Engine::Vector4 kHitMarkerColor = {1.0f, 1.0f, 1.0f, 1.0f};
	static constexpr Engine::Vector4 kKillMarkerColor = {1.0f, 0.25f, 0.2f, 1.0f};
};
