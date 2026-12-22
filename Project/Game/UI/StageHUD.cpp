#include "StageHUD.h"
#include "Sprite.h"
#include "SpriteCommon.h"
#include "TextureManager.h"
#include "WinAPI.h"
#include "objects/ComboCounter.h"
#include <algorithm>
#include <cmath>

using namespace Engine;

namespace{
	// 数字(0〜9, +, /)を横一列に並べたテクスチャ
	const std::string kDigitsTexture = "resource/UI/digits.png";
	// 残機アイコン
	const std::string kLifeIconTexture = "resource/UI/lifeIcon.png";
	// 壊した的の数の下地
	const std::string kPanelTexture = "resource/UI/panel.png";
	// 壊した的の数の横に置く標的のアイコン
	const std::string kTargetIconTexture = "resource/UI/targetIcon.png";
	// 連鎖数の吹き出し
	const std::string kComboBubbleTexture = "resource/UI/comboBubble.png";

	// 左上を基準点にするためのアンカー
	constexpr Vector2 kTopLeftAnchor = {0.0f, 0.0f};
	// 割れた残機アイコンの半分の数と、左半分・右半分の番号
	constexpr size_t kLifeHalfCount = 2;
	constexpr size_t kLeftHalfIndex = 0;
	// 半分の大きさ・位置を求めるための割合
	constexpr float kHalfRate = 0.5f;
	constexpr float kQuarterRate = 0.25f;
}

StageHUD::StageHUD() = default;
StageHUD::~StageHUD() = default;

// テクスチャの読み込みとスプライトの生成
void StageHUD::Initialize(SpriteCommon* spriteCommon){
	spriteCommon_ = spriteCommon;

	TextureManager* textureManager = TextureManager::GetInstance();
	textureManager->LoadTexture(kDigitsTexture);
	textureManager->LoadTexture(kLifeIconTexture);
	textureManager->LoadTexture(kPanelTexture);
	textureManager->LoadTexture(kTargetIconTexture);
	textureManager->LoadTexture(kComboBubbleTexture);

	// 位置は毎フレームのUpdate()で決めるため、ここでは生成と大きさの設定だけ行う
	auto createSprite = [spriteCommon](const std::string& texture,const Vector2& size,const Vector2& anchor){
		auto sprite = std::make_unique<Sprite>();
		sprite->Initialize(spriteCommon,texture);
		sprite->SetSize(size);
		sprite->SetAnchorPoint(anchor);
		return sprite;
	};

	counterPanel_ = createSprite(kPanelTexture,kPanelSize,kTopLeftAnchor);
	targetIcon_ = createSprite(kTargetIconTexture,{kTargetIconSize, kTargetIconSize},kCenterAnchor);
	comboBubble_ = createSprite(kComboBubbleTexture,kBubbleSize,kCenterAnchor);

	// 割れた残機アイコンは、テクスチャの左半分・右半分を切り出し、それぞれの中心で回す
	const Vector2 halfTextureSize = {kLifeIconTextureSize.x * kHalfRate, kLifeIconTextureSize.y};
	for(size_t i = 0; i < kLifeHalfCount; ++i){
		lifeCrackHalves_[i] = createSprite(kLifeIconTexture,{kLifeIconSize * kHalfRate, kLifeIconSize},kCenterAnchor);
		lifeCrackHalves_[i]->SetTextureLeftTop({halfTextureSize.x * static_cast<float>(i), 0.0f});
		lifeCrackHalves_[i]->SetTextureSize(halfTextureSize);
	}

	digitSprites_.reserve(kMaxDigitCount);
	for(size_t i = 0; i < kMaxDigitCount; ++i){
		auto digit = createSprite(kDigitsTexture,kGlyphSize,kCenterAnchor);
		// テクスチャ全体ではなく1文字分だけを切り出して使う
		digit->SetTextureSize(kGlyphSize);
		digitSprites_.push_back(std::move(digit));
	}
}

// 表示内容の更新
void StageHUD::Update(int lives,int maxLives,int destroyedCount,int totalCount,const ComboCounter& combo,bool canPlayLifeLoss,float deltaTime){
	usedDigitCount_ = 0;

	// 初めて出すときと、残機が増えた(やり直しで戻った)ときは、割れる動きをせずにすぐ合わせる
	if(shownLives_ < 0 || lives > shownLives_){
		shownLives_ = lives;
		crackingLifeIndex_ = -1;
	} else if(lives < shownLives_ && crackingLifeIndex_ < 0 && canPlayLifeLoss){
		// 残機が減っていたら、明るく出している一番右のアイコンを割り始める
		// 一度に2つ以上減ったときは、1つ割り終えてから次を割る
		--shownLives_;
		crackingLifeIndex_ = shownLives_;
		lifeCrackTimer_ = 0.0f;
	}

	// 残機アイコン(残機の最大値が変わったときだけ作り直す)
	while(static_cast<int>(lifeIcons_.size()) < maxLives){
		auto icon = std::make_unique<Sprite>();
		icon->Initialize(spriteCommon_,kLifeIconTexture);
		icon->SetSize({kLifeIconSize, kLifeIconSize});
		icon->SetAnchorPoint(kTopLeftAnchor);
		lifeIcons_.push_back(std::move(icon));
	}
	while(static_cast<int>(lifeIcons_.size()) > maxLives){
		lifeIcons_.pop_back();
	}
	UpdateLifeIcons(deltaTime);

	// 壊した的の数(右上)
	const float panelLeft = static_cast<float>(WinAPI::kClientWidth) - kScreenMargin - kPanelSize.x;
	const float panelTop = kScreenMargin;
	const float panelCenterY = panelTop + kPanelSize.y * kCenterAnchor.y;
	counterPanel_->SetPosition({panelLeft, panelTop});
	counterPanel_->Update();
	targetIcon_->SetPosition({panelLeft + kTargetIconOffsetX, panelCenterY});
	targetIcon_->Update();
	LayoutText(std::to_string(destroyedCount) + "/" + std::to_string(totalCount),{panelLeft + kCounterTextOffsetX, panelCenterY},kCounterCharHeight,kWhite);

	// 連鎖数の「+N」(壊した数の下)
	isComboVisible_ = combo.GetCombo() > 0;
	if(isComboVisible_){
		// 途切れる直前はだんだん薄くして、もうすぐ途切れることを伝える
		float alpha = combo.GetRemainingRate() / kComboFadeStartRate;
		if(alpha > 1.0f){
			alpha = 1.0f;
		}
		// 増えた瞬間に大きくして、壊した手応えを出す
		float scale = 1.0f + kComboPopScale * combo.GetPopRate();

		const Vector2 bubbleCenter = {
			static_cast<float>(WinAPI::kClientWidth) - kScreenMargin - kBubbleSize.x * kCenterAnchor.x,
			panelTop + kPanelSize.y + kBubbleGapY + kBubbleSize.y * kCenterAnchor.y
		};
		comboBubble_->SetPosition(bubbleCenter);
		comboBubble_->SetSize({kBubbleSize.x * scale, kBubbleSize.y * scale});
		comboBubble_->SetColor({kWhite.x, kWhite.y, kWhite.z, alpha});
		comboBubble_->Update();
		LayoutText("+" + std::to_string(combo.GetCombo()),bubbleCenter,kComboCharHeight * scale,{kWhite.x, kWhite.y, kWhite.z, alpha});
	}
}

// 数字の文字列を、数字用スプライトを並べて配置する
void StageHUD::LayoutText(const std::string& text,const Vector2& center,float charHeight,const Vector4& color){
	const float charWidth = charHeight * (kGlyphSize.x / kGlyphSize.y);
	const float advance = charWidth * kCharSpacingRate;
	// 文字列全体の幅から、1文字目の中心の位置を求める
	const float totalWidth = advance * static_cast<float>(text.size() - 1);
	float x = center.x - totalWidth * kCenterAnchor.x;

	for(char c : text){
		if(usedDigitCount_ >= digitSprites_.size()){
			return;
		}

		// 文字からテクスチャ上の番号を求める(0〜9 の後に + と / が並んでいる)
		int glyphIndex = 0;
		if(c == '+'){
			glyphIndex = kGlyphPlusIndex;
		} else if(c == '/'){
			glyphIndex = kGlyphSlashIndex;
		} else{
			glyphIndex = c - '0';
		}

		Sprite* sprite = digitSprites_[usedDigitCount_].get();
		sprite->SetTextureLeftTop({kGlyphSize.x * static_cast<float>(glyphIndex), 0.0f});
		sprite->SetPosition({x, center.y});
		sprite->SetSize({charWidth, charHeight});
		sprite->SetColor(color);
		sprite->Update();

		++usedDigitCount_;
		x += advance;
	}
}

// 残機アイコンの見た目を決める
// 割れている最中のアイコンは、最初は赤く左右に震わせ、その後は暗いアイコンの上に、左右の半分を離しながら回して落とし、薄くして消す
void StageHUD::UpdateLifeIcons(float deltaTime){
	if(crackingLifeIndex_ >= 0){
		lifeCrackTimer_ += deltaTime;
		if(lifeCrackTimer_ >= kLifeCrackShakeTime + kLifeCrackFallTime){
			crackingLifeIndex_ = -1;
		}
	}
	const bool isShaking = crackingLifeIndex_ >= 0 && lifeCrackTimer_ < kLifeCrackShakeTime;

	for(int i = 0; i < static_cast<int>(lifeIcons_.size()); ++i){
		Vector2 position = {kScreenMargin + kLifeIconSpacing * static_cast<float>(i), kScreenMargin};
		// 残っている残機は明るく、減った分は暗く表示する
		Vector4 color = (i < shownLives_)?kWhite:kLostLifeColor;
		if(i == crackingLifeIndex_ && isShaking){
			// 割れる前は赤く光らせ、左右に細かく震わせる
			position.x += std::sin(lifeCrackTimer_ * kLifeCrackShakeSpeed) * kLifeCrackShakeWidth;
			color = kLifeCrackShakeColor;
		}
		lifeIcons_[i]->SetPosition(position);
		lifeIcons_[i]->SetColor(color);
		lifeIcons_[i]->Update();
	}

	if(crackingLifeIndex_ < 0 || isShaking){
		return;
	}

	// 割れた左右の半分を、アイコンのあった場所から左右へ離し、少し跳ねてから落とす
	const float fallTime = lifeCrackTimer_ - kLifeCrackShakeTime;
	const float fallRate = (std::min)(fallTime / kLifeCrackFallTime,1.0f);
	const Vector2 iconCenter = {
		kScreenMargin + kLifeIconSpacing * static_cast<float>(crackingLifeIndex_) + kLifeIconSize * kHalfRate,
		kScreenMargin + kLifeIconSize * kHalfRate
	};
	const float sideOffset = kLifeIconSize * kQuarterRate + kLifeCrackSideSpeed * fallTime;
	const float downOffset = -kLifeCrackUpSpeed * fallTime + kLifeCrackGravity * fallTime * fallTime * kHalfRate;
	for(size_t i = 0; i < kLifeHalfCount; ++i){
		const float sideSign = (i == kLeftHalfIndex)?-1.0f:1.0f;
		lifeCrackHalves_[i]->SetPosition({iconCenter.x + sideOffset * sideSign, iconCenter.y + downOffset});
		lifeCrackHalves_[i]->SetRotation(kLifeCrackSpinSpeed * fallTime * sideSign);
		lifeCrackHalves_[i]->SetColor({kWhite.x, kWhite.y, kWhite.z, 1.0f - fallRate});
		lifeCrackHalves_[i]->Update();
	}
}

// 描画処理
void StageHUD::Draw(){
	if(!spriteCommon_){
		return;
	}

	spriteCommon_->Draw(); // 描画前処理

	for(auto& icon : lifeIcons_){
		icon->Draw();
	}
	// 割れた残機アイコンの半分は、震わせ終えてから暗いアイコンの上に重ねる
	if(crackingLifeIndex_ >= 0 && lifeCrackTimer_ >= kLifeCrackShakeTime){
		for(auto& half : lifeCrackHalves_){
			half->Draw();
		}
	}

	counterPanel_->Draw();
	targetIcon_->Draw();
	if(isComboVisible_){
		comboBubble_->Draw();
	}

	// 数字は下地・吹き出しの上に重ねる
	for(size_t i = 0; i < usedDigitCount_; ++i){
		digitSprites_[i]->Draw();
	}
}
