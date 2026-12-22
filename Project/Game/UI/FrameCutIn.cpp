#include "FrameCutIn.h"
#include "Sprite.h"
#include "SpriteCommon.h"
#include "TextureManager.h"
#include "WinAPI.h"
#include "Easing.h"
#include <algorithm>
#include <cmath>
#include <string>

using namespace Engine;

namespace{
	// tools/generate_frame_cutin_assets.py で生成した帯と文字の画像(文字の並びは FrameCutIn の文字の種類と同じ)
	const std::string kBandTexture = "resource/FrameChoice/cutInBand.png";
	const std::string kTextTextures[] = {
		"resource/FrameChoice/cutInTextPower.png",
		"resource/FrameChoice/cutInTextGuard.png",
		"resource/FrameChoice/cutInTextRapid.png",
		"resource/FrameChoice/cutInTextEnemyPower.png",
		"resource/FrameChoice/cutInTextEnemyGuard.png",
		"resource/FrameChoice/cutInTextEnemyRapid.png",
		"resource/FrameChoice/cutInTextEnemy.png",
	};
	// 画面を暗くする・光らせるのに使う白い画像(色はスプライトの色で付ける)
	const std::string kWhiteTexture = "resource/FrameChoice/frameWhite.png";
	// 白(画像の色をそのまま出す)と黒(画面を暗くする)。α値だけ変えて使う
	constexpr Vector4 kWhite = {1.0f, 1.0f, 1.0f, 1.0f};
	constexpr Vector4 kBlack = {0.0f, 0.0f, 0.0f, 1.0f};

	// 色の濃さだけを変えた色を返す
	Vector4 WithAlpha(const Vector4& color,float alpha){
		return {color.x, color.y, color.z, color.w * alpha};
	}
}

FrameCutIn::FrameCutIn() = default;
FrameCutIn::~FrameCutIn() = default;

// テクスチャの読み込みとスプライトの生成
// 位置・大きさ・回転・色は毎フレームの Update() で決めるため、ここでは生成と基準点の設定だけ行う
void FrameCutIn::Initialize(SpriteCommon* spriteCommon){
	static_assert(std::size(kTextTextures) == kTextCount,"文字の画像の数と文字の種類の数が合っていない");
	spriteCommon_ = spriteCommon;

	TextureManager* textureManager = TextureManager::GetInstance();
	textureManager->LoadTexture(kBandTexture);
	textureManager->LoadTexture(kWhiteTexture);
	for(const std::string& texture : kTextTextures){
		textureManager->LoadTexture(texture);
	}
	for(int kind = 0; kind < FrameKind::Count; ++kind){
		textureManager->LoadTexture(FrameKind::kLabelTextures[kind]);
	}

	auto makeSprite = [this](const std::string& texture){
		auto sprite = std::make_unique<Sprite>();
		sprite->Initialize(spriteCommon_,texture);
		sprite->SetAnchorPoint(kCenterAnchor);
		return sprite;
	};
	for(int lane = 0; lane < LaneCount; ++lane){
		bands_[lane] = makeSprite(kBandTexture);
		bands_[lane]->SetFlipX(kLaneLayouts[lane].isFlipped);
		for(int kind = 0; kind < FrameKind::Count; ++kind){
			icons_[lane][kind] = makeSprite(FrameKind::kLabelTextures[kind]);
		}
	}
	for(int i = 0; i < kTextCount; ++i){
		texts_[i] = makeSprite(kTextTextures[i]);
	}
	dim_ = makeSprite(kWhiteTexture);
	flash_ = makeSprite(kWhiteTexture);
}

// 出しているカットインをすべて消し、ゲームの速さを元に戻す
void FrameCutIn::Reset(){
	for(Lane& lane : lanes_){
		lane = Lane{};
	}
	flashTimer_ = 0.0f;
	timeScale_ = 1.0f;
	isLaneVisible_.fill(false);
	isDimVisible_ = false;
	isFlashVisible_ = false;
}

// プレイヤーが枠を選んだときのカットインを出す
void FrameCutIn::PlayPlayer(int kind){
	if(!FrameKind::IsValid(kind)){
		return;
	}
	Lane& lane = lanes_[PlayerLane];
	lane = Lane{};
	lane.isActive = true;
	lane.kinds[kind] = true;
	lane.textIndex = kind;
	lane.color = FrameKind::kColors[kind];

	// 選んだ瞬間に、画面全体を枠の色で一瞬光らせる
	flashTimer_ = kFlashDuration;
	flashColor_ = lane.color;
}

// 選ばなかった枠の力が敵に付いたときのカットインを出す
// プレイヤーのカットインを出している最中なら、プレイヤーの帯が抜け始めるまで待ってから出し、1本ずつ見せる
// 文字は、付いた力が1つならその種類の文字(「敵が 攻撃アップ!」など)、2つ以上なら「敵が パワーアップ!」にする
void FrameCutIn::PlayEnemy(const std::array<bool,FrameKind::Count>& kinds){
	const auto firstKind = std::find(kinds.begin(),kinds.end(),true);
	if(firstKind == kinds.end()){
		return;
	}
	const int firstKindIndex = static_cast<int>(std::distance(kinds.begin(),firstKind));
	const int kindCount = static_cast<int>(std::count(kinds.begin(),kinds.end(),true));
	const Lane& playerLane = lanes_[PlayerLane];
	const float delay = playerLane.isActive?(std::max)(playerLane.delay + kHoldEndTime - playerLane.timer,0.0f):0.0f;

	Lane& lane = lanes_[EnemyLane];
	lane = Lane{};
	lane.isActive = true;
	lane.delay = delay;
	lane.kinds = kinds;
	lane.textIndex = (kindCount == 1)?kEnemyTextStart + firstKindIndex:kEnemyMultiTextIndex;
	lane.color = FrameKind::kColors[firstKindIndex];
}

// 1本の帯の、今の濃さを求める
// 入ってくる間は濃くしていき、出している間はそのまま、抜けていく間は薄くする
float FrameCutIn::ComputeEnvelope(const Lane& lane){
	if(!lane.isActive || lane.delay > 0.0f){
		return 0.0f;
	}
	if(lane.timer < kSlideInDuration){
		return Easing::EaseOutCubic(lane.timer / kSlideInDuration);
	}
	if(lane.timer < kHoldEndTime){
		return 1.0f;
	}
	return (std::max)(1.0f - (lane.timer - kHoldEndTime) / (kEndTime - kHoldEndTime),0.0f);
}

// カットインの動きを進める
void FrameCutIn::Update(float deltaTime){
	flashTimer_ = (std::max)(flashTimer_ - deltaTime,0.0f);

	// 帯ごとに、待っている時間・出している時間を進め、抜けきったら消す
	bool isAnyActive = false;
	float maxEnvelope = 0.0f;
	for(Lane& lane : lanes_){
		if(!lane.isActive){
			continue;
		}
		if(lane.delay > 0.0f){
			lane.delay -= deltaTime;
		} else{
			lane.timer += deltaTime;
			if(lane.timer >= kEndTime){
				lane.isActive = false;
				continue;
			}
		}
		isAnyActive = true;
		maxEnvelope = (std::max)(maxEnvelope,ComputeEnvelope(lane));
	}

	// 出している間はゲームをゆっくりにする(急に止まったように見えないよう、目標の速さへ指数的に近づける)
	const float targetTimeScale = isAnyActive?kCutInTimeScale:1.0f;
	timeScale_ += (targetTimeScale - timeScale_) * (1.0f - std::exp(-kTimeScaleSharpness * deltaTime));

	const float screenWidth = static_cast<float>(WinAPI::kClientWidth);
	const float screenHeight = static_cast<float>(WinAPI::kClientHeight);
	const Vector2 screenCenter = {screenWidth * kCenterAnchor.x, screenHeight * kCenterAnchor.y};
	const Vector2 screenSize = {screenWidth, screenHeight};

	// 帯を出している間は画面全体を暗くし、帯と文字を目立たせる
	isDimVisible_ = maxEnvelope > 0.0f;
	if(isDimVisible_){
		PlaceSprite(*dim_,screenCenter,screenSize,0.0f,WithAlpha(kBlack,kDimAlpha * maxEnvelope));
	}
	// 枠を選んだ瞬間の光は、時間とともに薄くする
	isFlashVisible_ = flashTimer_ > 0.0f;
	if(isFlashVisible_){
		PlaceSprite(*flash_,screenCenter,screenSize,0.0f,WithAlpha(flashColor_,kFlashAlpha * flashTimer_ / kFlashDuration));
	}

	for(int lane = 0; lane < LaneCount; ++lane){
		isLaneVisible_[lane] = lanes_[lane].isActive && lanes_[lane].delay <= 0.0f;
		if(isLaneVisible_[lane]){
			LayoutLane(lane);
		}
	}
}

// 帯・マーク・文字のスプライトを置く
// 帯は入ってくる側の画面の外から帯に沿って滑り込み、出している間は止まり、反対側へ抜けていく
// マークは帯より少し遅れて大きく入ってきて元の大きさに戻り、文字はさらに遅れて大きくから叩きつけるように出る
void FrameCutIn::LayoutLane(int laneIndex){
	const Lane& lane = lanes_[laneIndex];
	const LaneLayout& layout = kLaneLayouts[laneIndex];

	// 抜けていく間の、帯に沿った動きと薄くする割合
	const float outRate = std::clamp((lane.timer - kHoldEndTime) / (kEndTime - kHoldEndTime),0.0f,1.0f);
	const float outOffset = -layout.enterSign * kSlideDistance * Easing::EaseInCubic(outRate);
	const float outAlpha = 1.0f - outRate;

	// 帯
	const float bandIn = Easing::EaseOutCubic(std::clamp(lane.timer / kSlideInDuration,0.0f,1.0f));
	const float bandOffset = layout.enterSign * kSlideDistance * (1.0f - bandIn) + outOffset;
	PlaceSprite(*bands_[laneIndex],AlongBand(layout,bandOffset),kBandSize,layout.angle,WithAlpha(lane.color,outAlpha));

	// マーク(2つ以上あるときは帯に沿って並べる)
	const float iconTime = lane.timer - kIconDelay;
	const float iconIn = Easing::EaseOutCubic(std::clamp(iconTime / kSlideInDuration,0.0f,1.0f));
	const float iconScale = Lerp(kIconPopScale,1.0f,Easing::EaseOutCubic(std::clamp(iconTime / kIconPopDuration,0.0f,1.0f)));
	const float iconAlpha = (iconTime >= 0.0f)?outAlpha:0.0f;
	const int iconCount = static_cast<int>(std::count(lane.kinds.begin(),lane.kinds.end(),true));
	int iconOrder = 0;
	for(int kind = 0; kind < FrameKind::Count; ++kind){
		if(!lane.kinds[kind]){
			continue;
		}
		const float spreadOffset = (static_cast<float>(iconOrder) - static_cast<float>(iconCount - 1) * kHalf) * kIconSpacing;
		const float iconOffset = layout.iconOffset + spreadOffset + layout.enterSign * kSlideDistance * (1.0f - iconIn) + outOffset;
		PlaceSprite(*icons_[laneIndex][kind],AlongBand(layout,iconOffset),{kIconSize.x * iconScale, kIconSize.y * iconScale},layout.angle,WithAlpha(kWhite,iconAlpha));
		++iconOrder;
	}

	// 文字
	const float textTime = lane.timer - kTextDelay;
	const float textRate = std::clamp(textTime / kTextSlamDuration,0.0f,1.0f);
	const float textScale = Lerp(kTextSlamScale,1.0f,Easing::EaseOutCubic(textRate));
	const float textAlpha = (textTime >= 0.0f)?textRate * outAlpha:0.0f;
	PlaceSprite(*texts_[lane.textIndex],AlongBand(layout,layout.textOffset + outOffset),{kTextSize.x * textScale, kTextSize.y * textScale},layout.angle,WithAlpha(kWhite,textAlpha));
}

// 帯に沿って、帯の中心から指定した距離の位置を求める
// スプライトの回転は正の角度で右下がりになるため、帯に沿った向きは (cos, sin) になる
Vector2 FrameCutIn::AlongBand(const LaneLayout& layout,float distance){
	const float centerX = static_cast<float>(WinAPI::kClientWidth) * kCenterXRate;
	const float centerY = static_cast<float>(WinAPI::kClientHeight) * layout.centerYRate;
	return {centerX + std::cos(layout.angle) * distance, centerY + std::sin(layout.angle) * distance};
}

// スプライトを中心・大きさ・回転・色で置き、行列を更新する
void FrameCutIn::PlaceSprite(Sprite& sprite,const Vector2& center,const Vector2& size,float rotation,const Vector4& color){
	sprite.SetPosition(center);
	sprite.SetSize(size);
	sprite.SetRotation(rotation);
	sprite.SetColor(color);
	sprite.Update();
}

// 描画処理
// 暗くする → 光らせる → プレイヤーの帯 → 敵の帯の順に重ね、帯ごとに 帯 → マーク → 文字 の順に描く
void FrameCutIn::Draw(){
	const bool isAnyLaneVisible = std::any_of(isLaneVisible_.begin(),isLaneVisible_.end(),[](bool isVisible){ return isVisible; });
	if(!spriteCommon_ || (!isAnyLaneVisible && !isDimVisible_ && !isFlashVisible_)){
		return;
	}
	spriteCommon_->Draw(); // 描画前処理

	if(isDimVisible_){
		dim_->Draw();
	}
	if(isFlashVisible_){
		flash_->Draw();
	}
	for(int laneIndex = 0; laneIndex < LaneCount; ++laneIndex){
		if(!isLaneVisible_[laneIndex]){
			continue;
		}
		const Lane& lane = lanes_[laneIndex];
		bands_[laneIndex]->Draw();
		for(int kind = 0; kind < FrameKind::Count; ++kind){
			if(lane.kinds[kind]){
				icons_[laneIndex][kind]->Draw();
			}
		}
		texts_[lane.textIndex]->Draw();
	}
}
