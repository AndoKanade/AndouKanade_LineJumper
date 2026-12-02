#include "FrameChoice.h"
#include "PlayerBulletManager.h"
#include "Sprite.h"
#include "SpriteCommon.h"
#include "TextureManager.h"
#include "GlobalVariables.h"
#include "WinAPI.h"
#include "Easing.h"
#include "Camera/CameraPose.h"
#include <algorithm>
#include <cmath>
#include <string>

namespace{
	// 縁・塗り・色づけに使う白い画像(色はスプライトの色で付ける)
	const std::string kWhiteTexture = "resource/white16x16.png";
	// 上向き(ワールド座標)
	constexpr Vector3 kWorldUp = {0.0f, 1.0f, 0.0f};
	// 白(画像の色をそのまま出す)
	constexpr Vector4 kWhite = {1.0f, 1.0f, 1.0f, 1.0f};

	// 調整項目の名前
	const char* kChoiceDurationKey = "frameChoiceDuration";
	const char* kChoiceTimeScaleKey = "frameChoiceTimeScale";
	const char* kTimeScaleSharpnessKey = "frameTimeScaleSharpness";
	const char* kExpandDurationKey = "frameExpandDuration";
	const char* kActiveDurationKey = "frameActiveDuration";
	const char* kEndDurationKey = "frameEndDuration";
	const char* kStartDistanceKey = "frameStartDistance";
	const char* kEndDistanceKey = "frameEndDistance";
	const char* kHeightKey = "frameHeight";
	const char* kSideOffsetKey = "frameSideOffset";
	const char* kHalfWidthKey = "frameHalfWidth";
	const char* kHalfHeightKey = "frameHalfHeight";
	const char* kHitRadiusKey = "frameHitRadius";
	const char* kTintAlphaKey = "frameTintAlpha";
	const char* kBorderThicknessKey = "frameBorderThickness";
	const char* kPlayerPowerDamageRateKey = "framePlayerPowerDamageRate";
	const char* kPlayerGuardDamageTakenRateKey = "framePlayerGuardDamageTakenRate";
	const char* kPlayerRapidFireIntervalRateKey = "framePlayerRapidFireIntervalRate";
	const char* kEnemyPowerDamageRateKey = "frameEnemyPowerDamageRate";
	const char* kEnemyGuardDamageTakenRateKey = "frameEnemyGuardDamageTakenRate";
	const char* kEnemyRapidTimeRateKey = "frameEnemyRapidTimeRate";

	// 色の濃さだけを変えた色を返す
	Vector4 WithAlpha(const Vector4& color,float alpha){
		return {color.x, color.y, color.z, color.w * alpha};
	}
}

FrameChoice::FrameChoice() = default;
FrameChoice::~FrameChoice() = default;

// 初期化処理
// ImGui の "Global Variables" ウィンドウから実行中に編集・保存できる(第3引数は保存済みJSONが無いときの初期値)
void FrameChoice::Initialize(SpriteCommon* spriteCommon,const char* paramGroup){
	spriteCommon_ = spriteCommon;
	paramGroup_ = paramGroup;

	TextureManager* textureManager = TextureManager::GetInstance();
	textureManager->LoadTexture(kWhiteTexture);
	for(const char* labelTexture : FrameKind::kLabelTextures){
		textureManager->LoadTexture(labelTexture);
	}

	// 白い画像のスプライトを作る(左上を基準点にして、左上と大きさで置く)
	auto makeWhiteSprite = [this](){
		auto sprite = std::make_unique<Sprite>();
		sprite->Initialize(spriteCommon_,kWhiteTexture);
		return sprite;
	};
	for(FrameSprites& sprites : frameSprites_){
		sprites.fill = makeWhiteSprite();
		for(auto& edge : sprites.edges){
			edge = makeWhiteSprite();
		}
		// 名前は枠の中央に置くため、画像の中心を基準点にする
		for(int kind = 0; kind < FrameKind::Count; ++kind){
			sprites.labels[kind] = std::make_unique<Sprite>();
			sprites.labels[kind]->Initialize(spriteCommon_,FrameKind::kLabelTextures[kind]);
			sprites.labels[kind]->SetAnchorPoint(kCenterAnchor);
		}
	}
	for(auto& edge : borderEdges_){
		edge = makeWhiteSprite();
	}
	tint_ = makeWhiteSprite();

	GlobalVariables* gv = GlobalVariables::GetInstance();
	gv->AddItem(paramGroup_,kChoiceDurationKey,kDefaultChoiceDuration);           // 枠が近づいてくる時間(秒)
	gv->AddItem(paramGroup_,kChoiceTimeScaleKey,kDefaultChoiceTimeScale);         // 枠を選んでいる間のゲームの進む速さ
	gv->AddItem(paramGroup_,kTimeScaleSharpnessKey,kDefaultTimeScaleSharpness);   // ゲームの進む速さの変わる速さ
	gv->AddItem(paramGroup_,kExpandDurationKey,kDefaultExpandDuration);           // 選んだ枠が広がるまでの時間(秒)
	gv->AddItem(paramGroup_,kActiveDurationKey,kDefaultActiveDuration);           // 力が続く時間(秒)
	gv->AddItem(paramGroup_,kEndDurationKey,kDefaultEndDuration);                 // 縁と色づきが消えていく時間(秒)
	gv->AddItem(paramGroup_,kStartDistanceKey,kDefaultStartDistance);             // 枠を出し始める距離
	gv->AddItem(paramGroup_,kEndDistanceKey,kDefaultEndDistance);                 // 枠が近づききる距離
	gv->AddItem(paramGroup_,kHeightKey,kDefaultHeight);                           // 枠の中心の高さ
	gv->AddItem(paramGroup_,kSideOffsetKey,kDefaultSideOffset);                   // 左右の枠の横のずれ
	gv->AddItem(paramGroup_,kHalfWidthKey,kDefaultHalfWidth);                     // 枠の横幅の半分
	gv->AddItem(paramGroup_,kHalfHeightKey,kDefaultHalfHeight);                   // 枠の縦幅の半分
	gv->AddItem(paramGroup_,kHitRadiusKey,kDefaultHitRadius);                     // 弾が当たったとみなす距離
	gv->AddItem(paramGroup_,kTintAlphaKey,kDefaultTintAlpha);                     // 画面全体の色づけの濃さ
	gv->AddItem(paramGroup_,kBorderThicknessKey,kDefaultBorderThickness);         // 画面の縁の太さ(ピクセル)
	gv->AddItem(paramGroup_,kPlayerPowerDamageRateKey,kDefaultPlayerPowerDamageRate);             // 攻撃の枠: プレイヤーの与えるダメージ
	gv->AddItem(paramGroup_,kPlayerGuardDamageTakenRateKey,kDefaultPlayerGuardDamageTakenRate);   // 防御の枠: プレイヤーの受けるダメージ
	gv->AddItem(paramGroup_,kPlayerRapidFireIntervalRateKey,kDefaultPlayerRapidFireIntervalRate); // 速さの枠: プレイヤーの連射の間隔
	gv->AddItem(paramGroup_,kEnemyPowerDamageRateKey,kDefaultEnemyPowerDamageRate);               // 攻撃の枠: 敵の与えるダメージ
	gv->AddItem(paramGroup_,kEnemyGuardDamageTakenRateKey,kDefaultEnemyGuardDamageTakenRate);     // 防御の枠: 敵の受けるダメージ
	gv->AddItem(paramGroup_,kEnemyRapidTimeRateKey,kDefaultEnemyRapidTimeRate);                   // 速さの枠: 敵の時間の進む速さ
}

// 何も出ていない状態に戻し、プレイヤー・敵に付いている力も消す
void FrameChoice::Reset(){
	state_ = State::Idle;
	stateTimer_ = 0.0f;
	timeScale_ = 1.0f;
	for(Frame& frame : frames_){
		frame = Frame{};
	}
	chosenIndex_ = -1;
	isChosenPending_ = false;
	ClearPowers();
	frameAlpha_ = 0.0f;
	borderAlpha_ = 0.0f;
	tintAlpha_ = 0.0f;
	borderRemainingRate_ = 0.0f;
}

// 枠を出し始める
// 2つとも出すときは左右に並べ、片方だけのときは真ん中に1つ出す
void FrameChoice::Begin(int leftKind,int rightKind){
	const bool hasLeft = FrameKind::IsValid(leftKind);
	const bool hasRight = FrameKind::IsValid(rightKind);
	if(!hasLeft && !hasRight){
		return;
	}

	// 前の枠の力が残っていても、新しい枠を選ぶときに消す(力が重なって強くなりすぎないようにする)
	ClearPowers();

	const bool hasBoth = hasLeft && hasRight;
	frames_[0] = Frame{};
	frames_[1] = Frame{};
	frames_[0].kind = hasLeft?leftKind:FrameKind::kNone;
	frames_[0].side = hasBoth?kLeftSide:kCenterSide;
	frames_[1].kind = hasRight?rightKind:FrameKind::kNone;
	frames_[1].side = hasBoth?kRightSide:kCenterSide;

	chosenIndex_ = -1;
	isChosenPending_ = false;
	state_ = State::Choosing;
	stateTimer_ = 0.0f;
}

// 更新処理
void FrameChoice::Update(float deltaTime,const Vector3& basePosition,const Vector3& railForward,const Vector3& cameraPosition,const Vector3& cameraForward,const Matrix4x4& viewProjection,PlayerBulletManager& bullets){
	const Params params = LoadParams();

	// 枠を選んでいる間と広がっている間はゲームをゆっくりにし、それ以外は元の速さへ戻す
	// 急に止まったように見えないよう、目標の速さへ指数的に近づける
	const bool isSlow = state_ == State::Choosing || state_ == State::Expanding;
	const float targetTimeScale = isSlow?params.choiceTimeScale:1.0f;
	timeScale_ += (targetTimeScale - timeScale_) * (1.0f - std::exp(-params.timeScaleSharpness * deltaTime));

	// 付いている力の残り時間を進め、時間がたったら消す(縁を出していれば消していく段階へ移る)
	if(hasPower_){
		powerTimer_ += deltaTime;
		if(powerTimer_ >= params.activeDuration){
			ClearPowers();
			if(state_ == State::Active){
				state_ = State::Ending;
				stateTimer_ = 0.0f;
			}
		}
	}

	stateTimer_ += deltaTime;
	switch(state_){
	case State::Choosing:
	{
		// 出し始めた距離から、近づききる距離まで寄せてくる
		const float approachRate = (params.choiceDuration > 0.0f)?(std::min)(stateTimer_ / params.choiceDuration,1.0f):1.0f;
		const float distance = Lerp(params.startDistance,params.endDistance,approachRate);
		UpdateFramePlacement(params,distance,basePosition,railForward,cameraPosition,cameraForward,viewProjection);

		// 弾が当たった枠を選ぶ(同じフレームに両方へ当たったときは左を優先する)
		for(int i = 0; i < static_cast<int>(frames_.size()); ++i){
			if(!FrameKind::IsValid(frames_[i].kind)){
				continue;
			}
			Model::BoundingSphere hitSphere;
			hitSphere.center = frames_[i].center;
			hitSphere.radius = params.hitRadius;
			if(bullets.CheckHit(hitSphere)){
				Choose(i);
				break;
			}
		}
		// どちらも撃たないまま近づききったら、出した枠の力をすべて敵に付ける
		if(state_ == State::Choosing && stateTimer_ >= params.choiceDuration){
			GiveAllToEnemy();
		}
		break;
	}
	case State::Expanding:
		// 広がり終えたら、選んだ枠を画面の縁にする(選ばれなかったときは何も出さない段階へ戻る)
		if(stateTimer_ >= params.expandDuration){
			state_ = (chosenIndex_ >= 0 && hasPower_)?State::Active:State::Idle;
			stateTimer_ = 0.0f;
		}
		break;
	case State::Ending:
		if(stateTimer_ >= params.endDuration){
			state_ = State::Idle;
			stateTimer_ = 0.0f;
		}
		break;
	case State::Idle:
	case State::Active:
		break;
	}

	// 段階に合わせて、描くものの濃さ・位置を決める
	const float screenWidth = static_cast<float>(WinAPI::kClientWidth);
	const float screenHeight = static_cast<float>(WinAPI::kClientHeight);
	const Vector2 screenMin = {0.0f, 0.0f};
	const Vector2 screenMax = {screenWidth, screenHeight};
	frameAlpha_ = 0.0f;
	borderAlpha_ = 0.0f;
	tintAlpha_ = 0.0f;

	// 枠を出している間・広がっている間は、左右の枠を描く
	if(state_ == State::Choosing || state_ == State::Expanding){
		const float pulse = 1.0f + kPulseAmount * std::sin(stateTimer_ * kPulseSpeed);
		const float fadeIn = (state_ == State::Choosing)?(std::min)(stateTimer_ / kFadeInDuration,1.0f):1.0f;
		const float expandRate = (state_ == State::Expanding && params.expandDuration > 0.0f)?Easing::EaseOutCubic((std::min)(stateTimer_ / params.expandDuration,1.0f)):0.0f;
		const float unchosenAlpha = (state_ == State::Expanding)?(std::max)(1.0f - stateTimer_ / kUnchosenFadeDuration,0.0f):1.0f;
		frameAlpha_ = fadeIn;

		for(int i = 0; i < static_cast<int>(frames_.size()); ++i){
			const Frame& frame = frames_[i];
			FrameSprites& sprites = frameSprites_[i];
			if(!FrameKind::IsValid(frame.kind) || (!frame.isOnScreen && i != chosenIndex_)){
				continue;
			}
			const Vector4& color = FrameKind::kColors[frame.kind];
			const bool isChosen = state_ == State::Expanding && i == chosenIndex_;

			// 選んだ枠は、選んだときの範囲から画面いっぱいへ広げ、縁を画面の縁の太さへ細くしていく
			Vector2 rectMin = frame.screenMin;
			Vector2 rectMax = frame.screenMax;
			float alpha = fadeIn;
			float contentAlpha = 1.0f;
			if(isChosen){
				rectMin = {Lerp(expandStartMin_.x,screenMin.x,expandRate), Lerp(expandStartMin_.y,screenMin.y,expandRate)};
				rectMax = {Lerp(expandStartMax_.x,screenMax.x,expandRate), Lerp(expandStartMax_.y,screenMax.y,expandRate)};
				contentAlpha = 1.0f - expandRate;
			} else if(state_ == State::Expanding){
				alpha = unchosenAlpha;
			}
			const float rectWidth = rectMax.x - rectMin.x;
			const float rectHeight = rectMax.y - rectMin.y;
			const float frameThickness = (expandStartMax_.y - expandStartMin_.y) * kFrameEdgeThicknessRate;
			const float thickness = isChosen?Lerp(frameThickness,params.borderThickness,expandRate):rectHeight * kFrameEdgeThicknessRate;

			PlaceSprite(*sprites.fill,rectMin,{rectWidth, rectHeight},WithAlpha(color,kFillAlpha * pulse * alpha * contentAlpha));
			LayoutEdges(sprites.edges,rectMin,rectMax,thickness,1.0f,WithAlpha(color,alpha));
			// 名前は枠の真ん中に、枠の横幅に合わせた大きさで置く
			const float labelWidth = rectWidth * kLabelWidthRate;
			Sprite& label = *sprites.labels[frame.kind];
			label.SetPosition({(rectMin.x + rectMax.x) * kCenterAnchor.x, (rectMin.y + rectMax.y) * kCenterAnchor.y});
			label.SetSize({labelWidth, labelWidth * kLabelAspect});
			label.SetColor(WithAlpha(kWhite,alpha * contentAlpha));
			label.Update();
		}

		// 選んだ枠が広がるのに合わせて、画面全体をその枠の色に色づけていく
		if(state_ == State::Expanding && chosenIndex_ >= 0){
			tintAlpha_ = params.tintAlpha * expandRate;
		}
	}

	// 選んだ枠が画面の縁になっている間は、力の残り時間に合わせて縁を端から消していく
	if(state_ == State::Active && FrameKind::IsValid(playerKind_)){
		borderRemainingRate_ = (params.activeDuration > 0.0f)?std::clamp(1.0f - powerTimer_ / params.activeDuration,0.0f,1.0f):0.0f;
		borderAlpha_ = 1.0f;
		tintAlpha_ = params.tintAlpha;
		LayoutEdges(borderEdges_,screenMin,screenMax,params.borderThickness,borderRemainingRate_,FrameKind::kColors[playerKind_]);
	}

	// 力が消えたら、色づきを薄くしていく
	if(state_ == State::Ending && chosenIndex_ >= 0){
		const float fadeRate = (params.endDuration > 0.0f)?(std::max)(1.0f - stateTimer_ / params.endDuration,0.0f):0.0f;
		tintAlpha_ = params.tintAlpha * fadeRate;
	}

	// 色づけの色は、選んだ枠の色にする
	if(tintAlpha_ > 0.0f && chosenIndex_ >= 0 && FrameKind::IsValid(frames_[chosenIndex_].kind)){
		PlaceSprite(*tint_,screenMin,{screenWidth, screenHeight},WithAlpha(FrameKind::kColors[frames_[chosenIndex_].kind],tintAlpha_));
	}
}

// 描画処理
// 色づけを一番奥に、その手前に画面の縁、さらに手前に枠を描く
void FrameChoice::Draw(){
	if(!spriteCommon_ || (frameAlpha_ <= 0.0f && borderAlpha_ <= 0.0f && tintAlpha_ <= 0.0f)){
		return;
	}
	spriteCommon_->Draw(); // 描画前処理

	if(tintAlpha_ > 0.0f){
		tint_->Draw();
	}
	if(borderAlpha_ > 0.0f){
		for(auto& edge : borderEdges_){
			edge->Draw();
		}
	}
	if(frameAlpha_ > 0.0f){
		for(int i = 0; i < static_cast<int>(frames_.size()); ++i){
			const Frame& frame = frames_[i];
			if(!FrameKind::IsValid(frame.kind) || (!frame.isOnScreen && i != chosenIndex_)){
				continue;
			}
			FrameSprites& sprites = frameSprites_[i];
			sprites.fill->Draw();
			for(auto& edge : sprites.edges){
				edge->Draw();
			}
			sprites.labels[frame.kind]->Draw();
		}
	}
}

// このフレームで枠が選ばれたかを取得し、選ばれていれば選ばれた枠の中心を返す
bool FrameChoice::ConsumeChosen(Vector3& outPosition){
	if(!isChosenPending_ || chosenIndex_ < 0){
		return false;
	}
	isChosenPending_ = false;
	outPosition = frames_[chosenIndex_].center;
	return true;
}

// プレイヤーの与えるダメージの倍率(攻撃の枠)
float FrameChoice::GetPlayerDamageRate() const{
	return (playerKind_ == FrameKind::Power)?GlobalVariables::GetInstance()->GetFloatValue(paramGroup_,kPlayerPowerDamageRateKey):1.0f;
}

// プレイヤーの受けるダメージの倍率(防御の枠)
float FrameChoice::GetPlayerDamageTakenRate() const{
	return (playerKind_ == FrameKind::Guard)?GlobalVariables::GetInstance()->GetFloatValue(paramGroup_,kPlayerGuardDamageTakenRateKey):1.0f;
}

// プレイヤーの連射の間隔の倍率(速さの枠)
float FrameChoice::GetPlayerFireIntervalRate() const{
	return (playerKind_ == FrameKind::Rapid)?GlobalVariables::GetInstance()->GetFloatValue(paramGroup_,kPlayerRapidFireIntervalRateKey):1.0f;
}

// 敵の与えるダメージの倍率(攻撃の枠)
float FrameChoice::GetEnemyDamageRate() const{
	return enemyKinds_[FrameKind::Power]?GlobalVariables::GetInstance()->GetFloatValue(paramGroup_,kEnemyPowerDamageRateKey):1.0f;
}

// 敵の受けるダメージの倍率(防御の枠)
float FrameChoice::GetEnemyDamageTakenRate() const{
	return enemyKinds_[FrameKind::Guard]?GlobalVariables::GetInstance()->GetFloatValue(paramGroup_,kEnemyGuardDamageTakenRateKey):1.0f;
}

// 敵の時間の進む速さの倍率(速さの枠)
float FrameChoice::GetEnemyTimeRate() const{
	return enemyKinds_[FrameKind::Rapid]?GlobalVariables::GetInstance()->GetFloatValue(paramGroup_,kEnemyRapidTimeRateKey):1.0f;
}

// 調整項目の値をまとめて読む(ImGui での編集がすぐ反映されるよう、毎フレーム読む)
FrameChoice::Params FrameChoice::LoadParams() const{
	const GlobalVariables* gv = GlobalVariables::GetInstance();
	Params params;
	params.choiceDuration = gv->GetFloatValue(paramGroup_,kChoiceDurationKey);
	params.choiceTimeScale = gv->GetFloatValue(paramGroup_,kChoiceTimeScaleKey);
	params.timeScaleSharpness = gv->GetFloatValue(paramGroup_,kTimeScaleSharpnessKey);
	params.expandDuration = gv->GetFloatValue(paramGroup_,kExpandDurationKey);
	params.activeDuration = gv->GetFloatValue(paramGroup_,kActiveDurationKey);
	params.endDuration = gv->GetFloatValue(paramGroup_,kEndDurationKey);
	params.startDistance = gv->GetFloatValue(paramGroup_,kStartDistanceKey);
	params.endDistance = gv->GetFloatValue(paramGroup_,kEndDistanceKey);
	params.height = gv->GetFloatValue(paramGroup_,kHeightKey);
	params.sideOffset = gv->GetFloatValue(paramGroup_,kSideOffsetKey);
	params.halfWidth = gv->GetFloatValue(paramGroup_,kHalfWidthKey);
	params.halfHeight = gv->GetFloatValue(paramGroup_,kHalfHeightKey);
	params.hitRadius = gv->GetFloatValue(paramGroup_,kHitRadiusKey);
	params.tintAlpha = gv->GetFloatValue(paramGroup_,kTintAlphaKey);
	params.borderThickness = gv->GetFloatValue(paramGroup_,kBorderThicknessKey);
	return params;
}

// 枠の3D空間の中心と、画面上の範囲を求め直す
// 枠はレールの進む向きの水平な前方に、まっすぐ立てて置く(上り下りのレールでも枠が傾かないようにする)
void FrameChoice::UpdateFramePlacement(const Params& params,float distance,const Vector3& basePosition,const Vector3& railForward,const Vector3& cameraPosition,const Vector3& cameraForward,const Matrix4x4& viewProjection){
	Vector3 forward = {railForward.x, 0.0f, railForward.z};
	const float horizontalLength = Length(forward);
	forward = (horizontalLength >= kMinHorizontalLength)?forward * (1.0f / horizontalLength):kFallbackForward;
	// 前方(0, 0, 1)のときに右(1, 0, 0)になる、水平な右方向
	const Vector3 right = {forward.z, 0.0f, -forward.x};

	const float screenWidth = static_cast<float>(WinAPI::kClientWidth);
	const float screenHeight = static_cast<float>(WinAPI::kClientHeight);
	for(Frame& frame : frames_){
		if(!FrameKind::IsValid(frame.kind)){
			continue;
		}
		frame.center = basePosition + forward * distance + kWorldUp * params.height + right * (frame.side * params.sideOffset);

		// カメラの後ろにあるときは、画面上の範囲が求まらないため描かない
		frame.isOnScreen = Dot(frame.center - cameraPosition,cameraForward) > kMinForwardDistance;
		if(!frame.isOnScreen){
			continue;
		}

		// 4つの角を画面上へ写し、それを囲む範囲を枠の画面上の範囲にする
		const Vector3 corners[kEdgeCount] = {
			frame.center - right * params.halfWidth + kWorldUp * params.halfHeight,
			frame.center + right * params.halfWidth + kWorldUp * params.halfHeight,
			frame.center + right * params.halfWidth - kWorldUp * params.halfHeight,
			frame.center - right * params.halfWidth - kWorldUp * params.halfHeight
		};
		frame.screenMin = {screenWidth, screenHeight};
		frame.screenMax = {0.0f, 0.0f};
		for(const Vector3& corner : corners){
			const Vector2 uv = CameraPoseMath::WorldToScreenUv(corner,viewProjection);
			const Vector2 pixel = {uv.x * screenWidth, uv.y * screenHeight};
			frame.screenMin = {(std::min)(frame.screenMin.x,pixel.x), (std::min)(frame.screenMin.y,pixel.y)};
			frame.screenMax = {(std::max)(frame.screenMax.x,pixel.x), (std::max)(frame.screenMax.y,pixel.y)};
		}
	}
}

// 指定した枠を選び、選ばなかった枠の力を敵に付ける
void FrameChoice::Choose(int frameIndex){
	ClearPowers();
	chosenIndex_ = frameIndex;
	playerKind_ = frames_[frameIndex].kind;
	for(int i = 0; i < static_cast<int>(frames_.size()); ++i){
		if(i != frameIndex && FrameKind::IsValid(frames_[i].kind)){
			enemyKinds_[frames_[i].kind] = true;
		}
	}
	hasPower_ = true;
	powerTimer_ = 0.0f;
	isChosenPending_ = true;

	// 選んだときの枠の画面上の範囲から広げ始める(画面に映っていなかったときは、画面の真ん中から広げる)
	const Frame& frame = frames_[frameIndex];
	if(frame.isOnScreen){
		expandStartMin_ = frame.screenMin;
		expandStartMax_ = frame.screenMax;
	} else{
		const Vector2 center = {static_cast<float>(WinAPI::kClientWidth) * kCenterAnchor.x, static_cast<float>(WinAPI::kClientHeight) * kCenterAnchor.y};
		expandStartMin_ = center;
		expandStartMax_ = center;
	}
	state_ = State::Expanding;
	stateTimer_ = 0.0f;
}

// 枠を選ばないまま近づききったときに、出した枠の力をすべて敵に付ける
// 枠は選ばれなかった枠と同じように消していく
void FrameChoice::GiveAllToEnemy(){
	ClearPowers();
	chosenIndex_ = -1;
	for(const Frame& frame : frames_){
		if(FrameKind::IsValid(frame.kind)){
			enemyKinds_[frame.kind] = true;
		}
	}
	hasPower_ = true;
	powerTimer_ = 0.0f;
	state_ = State::Expanding;
	stateTimer_ = 0.0f;
}

// 付いている力をプレイヤー・敵とも消す
void FrameChoice::ClearPowers(){
	playerKind_ = FrameKind::kNone;
	enemyKinds_.fill(false);
	hasPower_ = false;
	powerTimer_ = 0.0f;
}

// 長方形の縁の4辺を描くスプライトを並べる
// 縁を上 → 右 → 下 → 左の順に左上から時計回りにつながった線とみなし、消えた長さの分だけ始まりの側から消していく
void FrameChoice::LayoutEdges(std::array<std::unique_ptr<Sprite>,4>& edges,const Vector2& screenMin,const Vector2& screenMax,float thickness,float remainingRate,const Vector4& color){
	const float width = screenMax.x - screenMin.x;
	const float height = screenMax.y - screenMin.y;
	const float lengths[kEdgeCount] = {width, height, width, height};
	const float perimeter = (width + height) * 2.0f;
	const float consumed = perimeter * (1.0f - std::clamp(remainingRate,0.0f,1.0f));

	float segmentStart = 0.0f;
	for(int i = 0; i < kEdgeCount; ++i){
		// この辺のうち、消えた長さの分を除いた、残っている長さ
		const float consumedInSegment = std::clamp(consumed - segmentStart,0.0f,lengths[i]);
		const float visibleLength = lengths[i] - consumedInSegment;
		segmentStart += lengths[i];

		Vector2 leftTop = {0.0f, 0.0f};
		Vector2 size = {0.0f, 0.0f};
		switch(i){
		case 0: // 上の辺(左から右へ消えていく)
			leftTop = {screenMin.x + consumedInSegment, screenMin.y};
			size = {visibleLength, thickness};
			break;
		case 1: // 右の辺(上から下へ消えていく)
			leftTop = {screenMax.x - thickness, screenMin.y + consumedInSegment};
			size = {thickness, visibleLength};
			break;
		case 2: // 下の辺(右から左へ消えていく)
			leftTop = {screenMin.x, screenMax.y - thickness};
			size = {visibleLength, thickness};
			break;
		default: // 左の辺(下から上へ消えていく)
			leftTop = {screenMin.x, screenMin.y};
			size = {thickness, visibleLength};
			break;
		}
		// 消えきった辺は大きさを0にして見えなくする
		PlaceSprite(*edges[i],leftTop,size,(visibleLength > 0.0f)?color:WithAlpha(color,0.0f));
	}
}

// スプライトを左上と大きさで置き、色を付けて行列を更新する
void FrameChoice::PlaceSprite(Sprite& sprite,const Vector2& leftTop,const Vector2& size,const Vector4& color){
	sprite.SetPosition(leftTop);
	sprite.SetSize(size);
	sprite.SetColor(color);
	sprite.Update();
}
