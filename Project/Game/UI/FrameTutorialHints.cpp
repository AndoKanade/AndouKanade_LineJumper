#include "FrameTutorialHints.h"
#include "Sprite.h"
#include "SpriteCommon.h"
#include "TextureManager.h"
#include "WinAPI.h"
#include "Easing.h"
#include <algorithm>
#include <string>

using namespace Engine;

namespace{
	// tools/generate_tutorial_hints.py で生成した画像(並びは FrameTutorialHints::Hint と同じ)
	const std::string kHintTextures[] = {
		"resource/UI/hintFrameShoot.png",
		"resource/UI/hintFrameEnemy.png",
		"resource/UI/hintFramePower.png",
	};
	// 白(画像の色をそのまま出す)。α値だけ変えて使う
	constexpr Vector4 kWhite = {1.0f, 1.0f, 1.0f, 1.0f};
}

FrameTutorialHints::FrameTutorialHints() = default;
FrameTutorialHints::~FrameTutorialHints() = default;

// テクスチャの読み込みとスプライトの生成
// 位置・濃さは毎フレームのDraw()で決めるため、ここでは生成と大きさ・基準点の設定だけ行う
void FrameTutorialHints::Initialize(SpriteCommon* spriteCommon){
	static_assert(std::size(kHintTextures) == HintCount,"案内の画像の数と案内の種類の数が合っていない");
	spriteCommon_ = spriteCommon;

	for(int i = 0; i < HintCount; ++i){
		TextureManager::GetInstance()->LoadTexture(kHintTextures[i]);
		sprites_[i] = std::make_unique<Sprite>();
		sprites_[i]->Initialize(spriteCommon,kHintTextures[i]);
		sprites_[i]->SetSize(kSize);
		sprites_[i]->SetAnchorPoint(kCenterAnchor);
	}
}

// すべての案内を、まだ出していない状態に戻す
void FrameTutorialHints::Reset(){
	isDone_.fill(false);
	shownDurations_.fill(0.0f);
	currentHint_ = kNoHint;
	shownTimer_ = 0.0f;
	alpha_ = 0.0f;
	fadingHint_ = kNoHint;
	fadingAlpha_ = 0.0f;
	nextDelayTimer_ = 0.0f;
}

// 指定した案内を出す場面か
// どの案内も、レールを進んでいる間だけ出す
bool FrameTutorialHints::IsShowingScene(int hint,const Situation& situation) const{
	if(isDone_[hint] || !situation.isRiding){
		return false;
	}
	switch(hint){
	case ShootFrame:
		// 枠が立っている間に出し、撃てば力がもらえると伝える
		return situation.isChoosing;
	case EnemyPower:
		// 左右に2つ並んだ枠を選んでいる間と、敵に力が付いている間に出す(選ばずに通り過ぎたときも、敵に付いたことを伝える)
		return (situation.isChoosing && situation.choosingFrameCount >= kChoiceFrameCount) || situation.hasEnemyPower;
	case PowerTime:
		// 力をもらった後に出し、右下の札のゲージが力の残り時間だと伝える
		return situation.hasPlayerPower;
	default:
		return false;
	}
}

// 出す案内を決め、表示の動きを進める
void FrameTutorialHints::Update(const Situation& situation,float deltaTime){
	// 消えていく案内を薄くする
	if(fadingHint_ != kNoHint){
		fadingAlpha_ -= deltaTime / kFadeOutDuration;
		if(fadingAlpha_ <= 0.0f){
			fadingHint_ = kNoHint;
		}
	}

	// 枠を撃つ案内は、枠を撃って力をもらったら(案内を出す前でも)出し終える
	if(situation.hasPlayerPower){
		isDone_[ShootFrame] = true;
	}

	// 場面に合う案内のうち、先に並べたものを出す
	int nextHint = kNoHint;
	for(int hint = 0; hint < HintCount; ++hint){
		if(IsShowingScene(hint,situation)){
			nextHint = hint;
			break;
		}
	}

	// 出す案内が変わったら、出していた案内はその濃さから薄くして消し、少し間を置いてから次の案内を出す
	if(nextHint != currentHint_){
		if(currentHint_ != kNoHint && alpha_ > 0.0f){
			fadingHint_ = currentHint_;
			fadingAlpha_ = alpha_;
			nextDelayTimer_ = kNextHintDelay;
		}
		currentHint_ = nextHint;
		shownTimer_ = 0.0f;
		alpha_ = 0.0f;
	}
	if(currentHint_ == kNoHint){
		return;
	}

	// 前の案内が消えるのを待ってから出す
	nextDelayTimer_ = (std::max)(nextDelayTimer_ - deltaTime,0.0f);
	if(nextDelayTimer_ > 0.0f){
		return;
	}
	shownTimer_ += deltaTime;
	alpha_ = (std::min)(alpha_ + deltaTime / kFadeInDuration,1.0f);

	// 時間で出し終える案内は、出していた時間の合計が決めた時間に達したら出し終える(次のフレームで消し始める)
	shownDurations_[currentHint_] += deltaTime;
	if((currentHint_ == EnemyPower && shownDurations_[currentHint_] >= kEnemyPowerShowDuration) ||
		(currentHint_ == PowerTime && shownDurations_[currentHint_] >= kPowerTimeShowDuration)){
		isDone_[currentHint_] = true;
	}
}

// 描画処理(今の案内と、消えていく前の案内を描く)
// 出し始めは少し上から下りてくるように動かす
void FrameTutorialHints::Draw(){
	if(!spriteCommon_){
		return;
	}
	const bool hasCurrent = currentHint_ != kNoHint && alpha_ > 0.0f;
	if(!hasCurrent && fadingHint_ == kNoHint){
		return;
	}

	const float screenWidth = static_cast<float>(WinAPI::kClientWidth);
	const float screenHeight = static_cast<float>(WinAPI::kClientHeight);
	const Vector2 basePosition = {screenWidth * kCenterXRate, screenHeight * kHeightRate};

	spriteCommon_->Draw(); // 描画前処理
	if(fadingHint_ != kNoHint){
		Sprite& sprite = *sprites_[fadingHint_];
		sprite.SetPosition(basePosition);
		sprite.SetColor({kWhite.x, kWhite.y, kWhite.z, fadingAlpha_});
		sprite.Update();
		sprite.Draw();
	}
	if(hasCurrent){
		const float dropProgress = std::clamp(shownTimer_ / kDropDuration,0.0f,1.0f);
		const float drop = kDropDistance * (1.0f - Easing::EaseOutCubic(dropProgress));
		Sprite& sprite = *sprites_[currentHint_];
		sprite.SetPosition({basePosition.x, basePosition.y - drop});
		sprite.SetColor({kWhite.x, kWhite.y, kWhite.z, alpha_});
		sprite.Update();
		sprite.Draw();
	}
}
