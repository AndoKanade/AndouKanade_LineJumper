#include "Reticle.h"
#include "Sprite.h"
#include "SpriteCommon.h"
#include "TextureManager.h"
#include "WinAPI.h"
#include <algorithm>
#include <string>

using namespace Engine;

namespace{
	// 外枠のテクスチャ
	const std::string kOutlineTexture = "resource/Reticle/reticleOutline.png";
	// 中心ドットのテクスチャ
	const std::string kCenterTexture = "resource/Reticle/reticle.png";
	// ヒットマーカーのテクスチャ(tools/generate_hit_marker.py で生成)
	const std::string kHitMarkerTexture = "resource/Reticle/hitMarker.png";
}

Reticle::Reticle() = default;
Reticle::~Reticle() = default;

// スプライトの生成
void Reticle::Initialize(SpriteCommon* spriteCommon){
	spriteCommon_ = spriteCommon;

	TextureManager::GetInstance()->LoadTexture(kOutlineTexture);
	TextureManager::GetInstance()->LoadTexture(kCenterTexture);
	TextureManager::GetInstance()->LoadTexture(kHitMarkerTexture);

	// 外枠と中心ドットはどちらも画面中央に置く
	const Vector2 screenCenter = {
		static_cast<float>(WinAPI::kClientWidth) * kScreenCenterRate,
		static_cast<float>(WinAPI::kClientHeight) * kScreenCenterRate
	};

	outlineSprite_ = std::make_unique<Sprite>();
	outlineSprite_->Initialize(spriteCommon_,kOutlineTexture);
	outlineSprite_->SetSize(kSize);
	outlineSprite_->SetAnchorPoint(kCenterAnchor); // 中心を基準点にする
	outlineSprite_->SetPosition(screenCenter);

	centerSprite_ = std::make_unique<Sprite>();
	centerSprite_->Initialize(spriteCommon_,kCenterTexture);
	centerSprite_->SetSize(kSize);
	centerSprite_->SetAnchorPoint(kCenterAnchor);
	centerSprite_->SetPosition(screenCenter);

	// ヒットマーカーも中心を画面中央に置く(大きさ・色は出すたびに Update() で決める)
	hitMarkerSprite_ = std::make_unique<Sprite>();
	hitMarkerSprite_->Initialize(spriteCommon_,kHitMarkerTexture);
	hitMarkerSprite_->SetSize({kHitMarkerSize, kHitMarkerSize});
	hitMarkerSprite_->SetAnchorPoint(kCenterAnchor);
	hitMarkerSprite_->SetPosition(screenCenter);
}

// 更新処理
// ヒットマーカーは、出た瞬間に大きく出してから元の大きさへ縮め、後半で薄くして消す
void Reticle::Update(float deltaTime){
	if(outlineSprite_) outlineSprite_->Update();
	if(centerSprite_) centerSprite_->Update();

	const float duration = isKillMarker_?kKillMarkerDuration:kHitMarkerDuration;
	hitMarkerTimer_ = (std::min)(hitMarkerTimer_ + deltaTime,duration);
	UpdateHitMarkerSprite();
}

// ヒットマーカーの大きさ・色を、出し始めてからの経過時間に合わせる
// 出た瞬間は大きく、経過時間の割合の2乗で元の大きさへ縮め、決めた割合を過ぎたら薄くしていく
void Reticle::UpdateHitMarkerSprite(){
	const float duration = isKillMarker_?kKillMarkerDuration:kHitMarkerDuration;
	if(!hitMarkerSprite_ || hitMarkerTimer_ >= duration){
		return;
	}
	const float progress = hitMarkerTimer_ / duration;
	const float popRate = 1.0f - progress;
	const float size = (isKillMarker_?kKillMarkerSize:kHitMarkerSize) * (1.0f + kMarkerPopScale * popRate * popRate);
	const float alpha = (progress < kMarkerFadeStartRate)?1.0f:(1.0f - progress) / (1.0f - kMarkerFadeStartRate);
	const Vector4& color = isKillMarker_?kKillMarkerColor:kHitMarkerColor;
	hitMarkerSprite_->SetSize({size, size});
	hitMarkerSprite_->SetColor({color.x, color.y, color.z, color.w * alpha});
	hitMarkerSprite_->Update();
}

// 狙えているときはレティクル中心を赤く、それ以外は白のままにする
void Reticle::SetAiming(bool isAiming){
	if(centerSprite_){
		centerSprite_->SetColor(isAiming?kAimingColor:kNormalColor);
	}
}

// 弾が当たったことを知らせ、ヒットマーカーを最初から出す
void Reticle::NotifyHit(bool isKill){
	const bool isShowingKillMarker = isKillMarker_ && hitMarkerTimer_ < kKillMarkerDuration;
	if(!isKill && isShowingKillMarker){
		return;
	}
	isKillMarker_ = isKill;
	hitMarkerTimer_ = 0.0f;
	UpdateHitMarkerSprite();
}

// 描画処理(2D描画のため、SpriteCommonの描画前処理を先に呼ぶ)
void Reticle::Draw(){
	if((!outlineSprite_ && !centerSprite_) || !spriteCommon_){
		return;
	}

	spriteCommon_->Draw(); // 描画前処理
	if(outlineSprite_) outlineSprite_->Draw(); // 外枠を先に描画
	if(centerSprite_) centerSprite_->Draw();   // 中心ドットを上から重ねる
	// ヒットマーカーは出している間だけ、一番上に重ねる
	const float duration = isKillMarker_?kKillMarkerDuration:kHitMarkerDuration;
	if(hitMarkerSprite_ && hitMarkerTimer_ < duration){
		hitMarkerSprite_->Draw();
	}
}
