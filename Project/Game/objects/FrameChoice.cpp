#include "FrameChoice.h"
#include "PlayerBulletManager.h"
#include "Obj3D.h"
#include "Obj3DCommon.h"
#include "ModelManager.h"
#include "CameraManager.h"
#include "Camera.h"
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

using namespace Engine;

namespace{
	// 縁・塗りに使う白い板のモデルと、2Dの縁・塗り・色づけに使う白い画像(色は板・スプライトの色で付ける)
	const std::string kQuadModel = "FrameChoice/frameQuad.obj";
	const std::string kWhiteTexture = "resource/FrameChoice/frameWhite.png";
	// 力が付いている間に画面のまわりに出す枠(画面と同じ大きさ)と、残り時間の札(白い所に枠の色を掛ける。tools/generate_frame_cutin_assets.py で生成する)
	const std::string kPowerFrameTexture = "resource/FrameChoice/powerFrame.png";
	const std::string kPowerTagTexture = "resource/FrameChoice/powerTag.png";
	// 上向き(ワールド座標)
	constexpr Vector3 kWorldUp = {0.0f, 1.0f, 0.0f};
	// 白(画像の色をそのまま出す)
	constexpr Vector4 kWhite = {1.0f, 1.0f, 1.0f, 1.0f};
	// 半透明の板は完全に透明なピクセルだけ捨てる
	constexpr float kTranslucentAlphaCutoff = 0.0f;

	// 調整項目の名前
	const char* kPlaceDistanceKey = "framePlaceDistance";
	const char* kMaxChoiceDurationKey = "frameMaxChoiceDuration";
	const char* kChoiceTimeScaleKey = "frameChoiceTimeScale";
	const char* kTimeScaleSharpnessKey = "frameTimeScaleSharpness";
	const char* kExpandDurationKey = "frameExpandDuration";
	const char* kActiveDurationKey = "frameActiveDuration";
	const char* kEndDurationKey = "frameEndDuration";
	const char* kHeightKey = "frameHeight";
	const char* kSideOffsetKey = "frameSideOffset";
	const char* kHalfWidthKey = "frameHalfWidth";
	const char* kHalfHeightKey = "frameHalfHeight";
	const char* kEdgeThicknessKey = "frameEdgeThickness";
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

	// 2つの色を割合で混ぜた色を返す
	Vector4 LerpColor(const Vector4& from,const Vector4& to,float t){
		return {Lerp(from.x,to.x,t), Lerp(from.y,to.y,t), Lerp(from.z,to.z,t), Lerp(from.w,to.w,t)};
	}
}

FrameChoice::FrameChoice() = default;
FrameChoice::~FrameChoice() = default;

// 初期化処理
// ImGui の "Global Variables" ウィンドウから実行中に編集・保存できる(第3引数は保存済みJSONが無いときの初期値)
void FrameChoice::Initialize(Obj3dCommon* objCommon,SpriteCommon* spriteCommon,const char* paramGroup){
	spriteCommon_ = spriteCommon;
	paramGroup_ = paramGroup;

	ModelManager* modelManager = ModelManager::GetInstance();
	modelManager->LoadModel(kQuadModel);
	TextureManager* textureManager = TextureManager::GetInstance();
	textureManager->LoadTexture(kWhiteTexture);
	textureManager->LoadTexture(kPowerFrameTexture);
	textureManager->LoadTexture(kPowerTagTexture);
	for(int kind = 0; kind < FrameKind::Count; ++kind){
		modelManager->LoadModel(FrameKind::kLabelModels[kind]);
		textureManager->LoadTexture(FrameKind::kLabelTextures[kind]);
	}

	// 3Dの板は光の影響を受けずに設定した色のまま見せ、半透明のまま描き、遠くの物を空に溶け込ませる処理もかけない
	auto makeQuad = [objCommon](const std::string& modelPath){
		auto obj = std::make_unique<Obj3D>();
		obj->Initialize(objCommon);
		obj->SetModel(modelPath);
		obj->SetUseSceneDistanceFade(false);
		if(Model::Material* material = obj->GetMaterial()){
			material->enableLighting = 0;
			material->alphaCutoff = kTranslucentAlphaCutoff;
		}
		return obj;
	};
	for(FrameObjects& objects : frameObjects_){
		objects.fill = makeQuad(kQuadModel);
		for(auto& edge : objects.edges){
			edge = makeQuad(kQuadModel);
		}
		// マークの板のモデルは、枠を立てるときに種類に合わせて差し替える
		objects.label = makeQuad(FrameKind::kLabelModels[0]);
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
		// マークは枠の中央に置くため、画像の中心を基準点にする
		for(int kind = 0; kind < FrameKind::Count; ++kind){
			sprites.labels[kind] = std::make_unique<Sprite>();
			sprites.labels[kind]->Initialize(spriteCommon_,FrameKind::kLabelTextures[kind]);
			sprites.labels[kind]->SetAnchorPoint(kCenterAnchor);
		}
	}
	tint_ = makeWhiteSprite();

	// 画面のまわりの枠は、画面の真ん中を中心に大きさを変えるため、画像の中心を基準点にする
	borderFrame_ = std::make_unique<Sprite>();
	borderFrame_->Initialize(spriteCommon_,kPowerFrameTexture);
	borderFrame_->SetAnchorPoint(kCenterAnchor);
	// 札とゲージは左上を基準点にして、左上と大きさで置く(ゲージは幅を縮めて残り時間を見せる)
	tag_ = std::make_unique<Sprite>();
	tag_->Initialize(spriteCommon_,kPowerTagTexture);
	tagGauge_ = makeWhiteSprite();
	for(int kind = 0; kind < FrameKind::Count; ++kind){
		tagIcons_[kind] = std::make_unique<Sprite>();
		tagIcons_[kind]->Initialize(spriteCommon_,FrameKind::kLabelTextures[kind]);
		tagIcons_[kind]->SetAnchorPoint(kCenterAnchor);
	}

	GlobalVariables* gv = GlobalVariables::GetInstance();
	gv->AddItem(paramGroup_,kPlaceDistanceKey,kDefaultPlaceDistance);             // 枠を立てる、レールに沿って先の距離
	gv->AddItem(paramGroup_,kMaxChoiceDurationKey,kDefaultMaxChoiceDuration);     // 枠を選べる最大の時間(秒)
	gv->AddItem(paramGroup_,kChoiceTimeScaleKey,kDefaultChoiceTimeScale);         // 枠を選んでいる間のゲームの進む速さ
	gv->AddItem(paramGroup_,kTimeScaleSharpnessKey,kDefaultTimeScaleSharpness);   // ゲームの進む速さの変わる速さ
	gv->AddItem(paramGroup_,kExpandDurationKey,kDefaultExpandDuration);           // 選んだ枠が広がるまでの時間(秒)
	gv->AddItem(paramGroup_,kActiveDurationKey,kDefaultActiveDuration);           // 力が続く時間(秒)
	gv->AddItem(paramGroup_,kEndDurationKey,kDefaultEndDuration);                 // 色づきが消えていく時間(秒)
	gv->AddItem(paramGroup_,kHeightKey,kDefaultHeight);                           // 枠の中心の高さ
	gv->AddItem(paramGroup_,kSideOffsetKey,kDefaultSideOffset);                   // 左右の枠の横のずれ
	gv->AddItem(paramGroup_,kHalfWidthKey,kDefaultHalfWidth);                     // 枠の横幅の半分
	gv->AddItem(paramGroup_,kHalfHeightKey,kDefaultHalfHeight);                   // 枠の縦幅の半分
	gv->AddItem(paramGroup_,kEdgeThicknessKey,kDefaultEdgeThickness);             // 枠の縁の太さ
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
	isEnemyPoweredPending_ = false;
	ClearPowers();
	releaseKind_ = FrameKind::kNone;
	releaseRemainingRate_ = 0.0f;
	isFrameObjectVisible_.fill(false);
	isChosenSpriteVisible_ = false;
	isBorderVisible_ = false;
	isTintVisible_ = false;
}

// ステージが終わったときに、付いている力をすぐ消す
// プレイヤーに力が付いていて画面のまわりの枠を出していたときだけ、消える動きを見せる(それ以外は何も出ていない状態に戻すだけ)
void FrameChoice::Release(){
	const bool hasBorder = state_ == State::Active && FrameKind::IsValid(playerKind_);
	if(!hasBorder){
		Reset();
		return;
	}
	const Params params = LoadParams();
	releaseKind_ = playerKind_;
	releaseRemainingRate_ = (params.activeDuration > 0.0f)?std::clamp(1.0f - powerTimer_ / params.activeDuration,0.0f,1.0f):0.0f;
	ClearPowers();
	isChosenPending_ = false;
	isEnemyPoweredPending_ = false;
	state_ = State::Releasing;
	stateTimer_ = 0.0f;
}

// 枠を立てる、プレイヤーからレールに沿って先の距離を取得
float FrameChoice::GetPlaceDistance() const{
	return GlobalVariables::GetInstance()->GetFloatValue(paramGroup_,kPlaceDistanceKey);
}

// 枠を立て始める
// 枠はレールの進む向きの水平な向きに対して垂直に、プレイヤーの来る方へ向けて立てる(上り下りのレールでも枠が傾かないようにする)
// 2つとも出すときは左右に並べ、片方だけのときは真ん中に1つ出す
void FrameChoice::Begin(int leftKind,int rightKind,const Vector3& anchorPosition,const Vector3& anchorForward){
	const bool hasLeft = FrameKind::IsValid(leftKind);
	const bool hasRight = FrameKind::IsValid(rightKind);
	if(!hasLeft && !hasRight){
		return;
	}

	// 前の枠の力が残っていても、新しい枠を選ぶときに消す(力が重なって強くなりすぎないようにする)
	ClearPowers();

	anchor_ = anchorPosition;
	Vector3 forward = {anchorForward.x, 0.0f, anchorForward.z};
	const float horizontalLength = Length(forward);
	forward_ = (horizontalLength >= kMinHorizontalLength)?forward * (1.0f / horizontalLength):kFallbackForward;
	// 前方(0, 0, 1)のときに右(1, 0, 0)になる、水平な右方向
	right_ = {forward_.z, 0.0f, -forward_.x};
	// 板の表(+Z)をプレイヤーの来る方(進む向きの逆)へ向ける回転
	yaw_ = std::atan2(-forward_.x,-forward_.z);

	const Params params = LoadParams();
	const bool hasBoth = hasLeft && hasRight;
	const int kinds[] = {hasLeft?leftKind:FrameKind::kNone, hasRight?rightKind:FrameKind::kNone};
	const float sides[] = {hasBoth?kLeftSide:kCenterSide, hasBoth?kRightSide:kCenterSide};
	for(int i = 0; i < static_cast<int>(frames_.size()); ++i){
		frames_[i] = Frame{};
		frames_[i].kind = kinds[i];
		frames_[i].center = anchor_ + kWorldUp * params.height + right_ * (sides[i] * params.sideOffset);
		if(FrameKind::IsValid(kinds[i])){
			frameObjects_[i].label->SetModel(FrameKind::kLabelModels[kinds[i]]);
		}
	}

	chosenIndex_ = -1;
	isChosenPending_ = false;
	isEnemyPoweredPending_ = false;
	state_ = State::Choosing;
	stateTimer_ = 0.0f;
}

// 更新処理
void FrameChoice::Update(float deltaTime,const Vector3& basePosition,const Vector3& cameraPosition,const Vector3& cameraForward,const Matrix4x4& viewProjection,PlayerBulletManager& bullets){
	const Params params = LoadParams();

	// 枠を選んでいる間と広がっている間はゲームをゆっくりにし、それ以外は元の速さへ戻す
	// 急に止まったように見えないよう、目標の速さへ指数的に近づける
	const bool isSlow = state_ == State::Choosing || state_ == State::Expanding;
	const float targetTimeScale = isSlow?params.choiceTimeScale:1.0f;
	timeScale_ += (targetTimeScale - timeScale_) * (1.0f - std::exp(-params.timeScaleSharpness * deltaTime));

	// 付いている力の残り時間を進め、時間がたったら消す(縁を出していれば色づきを消していく段階へ移る)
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
		// 枠の画面上の範囲は、選んだ瞬間に2Dの絵へ切り替える位置に使う
		UpdateScreenRects(params,cameraPosition,cameraForward,viewProjection);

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
		// どちらも撃たないまま枠のそばを通り過ぎたら、出した枠の力をすべて敵に付ける
		// レールの終点で止まったときなどに枠が残り続けないよう、最大の時間がたったときも同じにする
		if(state_ == State::Choosing){
			const bool hasPassed = Dot(basePosition - anchor_,forward_) > kPassDistance;
			if(hasPassed || stateTimer_ >= params.maxChoiceDuration){
				GiveAllToEnemy();
			}
		}
		break;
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
	case State::Releasing:
		if(stateTimer_ >= kReleaseDuration){
			Reset();
		}
		break;
	case State::Idle:
	case State::Active:
		break;
	}

	// 立てている枠は3Dの板で描く(選んだ枠は2Dの絵へ切り替えたため、選ばなかった枠だけを消しながら描く)
	isFrameObjectVisible_.fill(false);
	if(state_ == State::Choosing){
		const float fadeIn = (std::min)(stateTimer_ / kFadeInDuration,1.0f);
		const float pulse = 1.0f + kPulseAmount * std::sin(stateTimer_ * kPulseSpeed);
		UpdateFrameObjects(params,fadeIn,pulse);
	} else if(state_ == State::Expanding){
		const float unchosenAlpha = (std::max)(1.0f - stateTimer_ / kUnchosenFadeDuration,0.0f);
		UpdateFrameObjects(params,unchosenAlpha,1.0f);
	}

	UpdateSprites(params);
}

// 3D空間に立てた枠を描く
// 中の塗りを先に描き、縁とマークはそれより少し手前に置いて後から描く
void FrameChoice::Draw3D(){
	for(int i = 0; i < static_cast<int>(frames_.size()); ++i){
		if(!isFrameObjectVisible_[i]){
			continue;
		}
		FrameObjects& objects = frameObjects_[i];
		DrawQuad(*objects.fill);
		for(auto& edge : objects.edges){
			DrawQuad(*edge);
		}
		DrawQuad(*objects.label);
	}
}

// 選んだ枠が広がる2Dの絵と、画面の縁・色づけを描く
// 色づけを一番奥に、その手前に画面の縁、さらに手前に広がっていく枠を描く
void FrameChoice::Draw2D(){
	if(!spriteCommon_ || (!isChosenSpriteVisible_ && !isBorderVisible_ && !isTintVisible_)){
		return;
	}
	spriteCommon_->Draw(); // 描画前処理

	if(isTintVisible_){
		tint_->Draw();
	}
	if(isBorderVisible_ && FrameKind::IsValid(borderKind_)){
		borderFrame_->Draw();
		tag_->Draw();
		tagGauge_->Draw();
		tagIcons_[borderKind_]->Draw();
	}
	if(isChosenSpriteVisible_ && chosenIndex_ >= 0){
		FrameSprites& sprites = frameSprites_[chosenIndex_];
		sprites.fill->Draw();
		for(auto& edge : sprites.edges){
			edge->Draw();
		}
		sprites.labels[frames_[chosenIndex_].kind]->Draw();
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

// このフレームで敵に力が付いたかを取得し、付いていれば敵に力を渡した枠を返す
// 選ばれた枠の力はプレイヤーに付いたため除き、選ばれなかった枠(どれも選ばれなかったときはすべての枠)を返す
int FrameChoice::ConsumeEnemyPowered(std::array<GivenFrame,kMaxGivenFrameCount>& outFrames){
	if(!isEnemyPoweredPending_){
		return 0;
	}
	isEnemyPoweredPending_ = false;
	int count = 0;
	for(int i = 0; i < static_cast<int>(frames_.size()) && count < kMaxGivenFrameCount; ++i){
		if(i == chosenIndex_ || !FrameKind::IsValid(frames_[i].kind)){
			continue;
		}
		outFrames[count].kind = frames_[i].kind;
		outFrames[count].center = frames_[i].center;
		outFrames[count].color = FrameKind::kColors[frames_[i].kind];
		++count;
	}
	return count;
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

// 今立てている枠の数
int FrameChoice::GetChoosingFrameCount() const{
	if(state_ != State::Choosing){
		return 0;
	}
	int count = 0;
	for(const Frame& frame : frames_){
		if(FrameKind::IsValid(frame.kind)){
			++count;
		}
	}
	return count;
}

// 敵に付いている枠の力の色を取得する
// 付いている力の中から、力が付いてからの経過時間で順に1つ選ぶ
bool FrameChoice::GetEnemyPowerColor(Vector4& outColor) const{
	if(!hasPower_){
		return false;
	}
	int powerCount = 0;
	for(bool hasKind : enemyKinds_){
		if(hasKind){
			++powerCount;
		}
	}
	if(powerCount == 0){
		return false;
	}

	// 何番目に付いている力の色を出すか(1つだけのときは常にその色)
	const int colorOrder = static_cast<int>(powerTimer_ / kEnemyPowerColorCycleDuration) % powerCount;
	int order = 0;
	for(int kind = 0; kind < FrameKind::Count; ++kind){
		if(!enemyKinds_[kind]){
			continue;
		}
		if(order == colorOrder){
			outColor = FrameKind::kColors[kind];
			return true;
		}
		++order;
	}
	return false;
}

// 調整項目の値をまとめて読む(ImGui での編集がすぐ反映されるよう、毎フレーム読む)
FrameChoice::Params FrameChoice::LoadParams() const{
	const GlobalVariables* gv = GlobalVariables::GetInstance();
	Params params;
	params.maxChoiceDuration = gv->GetFloatValue(paramGroup_,kMaxChoiceDurationKey);
	params.choiceTimeScale = gv->GetFloatValue(paramGroup_,kChoiceTimeScaleKey);
	params.timeScaleSharpness = gv->GetFloatValue(paramGroup_,kTimeScaleSharpnessKey);
	params.expandDuration = gv->GetFloatValue(paramGroup_,kExpandDurationKey);
	params.activeDuration = gv->GetFloatValue(paramGroup_,kActiveDurationKey);
	params.endDuration = gv->GetFloatValue(paramGroup_,kEndDurationKey);
	params.height = gv->GetFloatValue(paramGroup_,kHeightKey);
	params.sideOffset = gv->GetFloatValue(paramGroup_,kSideOffsetKey);
	params.halfWidth = gv->GetFloatValue(paramGroup_,kHalfWidthKey);
	params.halfHeight = gv->GetFloatValue(paramGroup_,kHalfHeightKey);
	params.edgeThickness = gv->GetFloatValue(paramGroup_,kEdgeThicknessKey);
	params.hitRadius = gv->GetFloatValue(paramGroup_,kHitRadiusKey);
	params.tintAlpha = gv->GetFloatValue(paramGroup_,kTintAlphaKey);
	params.borderThickness = gv->GetFloatValue(paramGroup_,kBorderThicknessKey);
	return params;
}

// 立てた枠の3Dの板の位置・向き・色を決める
// 選んだ枠は2Dの絵へ切り替えたため描かない
void FrameChoice::UpdateFrameObjects(const Params& params,float alpha,float pulse){
	// 縁・マークを中の塗りより手前へ出す向き(プレイヤーの来る方)
	const Vector3 toPlayer = -forward_;
	const float halfThickness = params.edgeThickness * 0.5f;
	for(int i = 0; i < static_cast<int>(frames_.size()); ++i){
		const Frame& frame = frames_[i];
		if(!FrameKind::IsValid(frame.kind) || i == chosenIndex_ || alpha <= 0.0f){
			continue;
		}
		isFrameObjectVisible_[i] = true;
		FrameObjects& objects = frameObjects_[i];
		const Vector4 edgeColor = WithAlpha(FrameKind::kColors[frame.kind],alpha);

		PlaceQuad(*objects.fill,frame.center,params.halfWidth,params.halfHeight,WithAlpha(FrameKind::kColors[frame.kind],kFillAlpha * pulse * alpha));

		// 縁の4辺は、外側の線が枠の大きさにぴったり合うよう、太さの半分だけ内側に置く(上・右・下・左)
		const Vector3 edgeCenter = frame.center + toPlayer * kEdgeDepthOffset;
		const float horizontalOffset = params.halfWidth - halfThickness;
		const float verticalOffset = params.halfHeight - halfThickness;
		PlaceQuad(*objects.edges[0],edgeCenter + kWorldUp * verticalOffset,params.halfWidth,halfThickness,edgeColor);
		PlaceQuad(*objects.edges[1],edgeCenter + right_ * horizontalOffset,halfThickness,params.halfHeight,edgeColor);
		PlaceQuad(*objects.edges[2],edgeCenter - kWorldUp * verticalOffset,params.halfWidth,halfThickness,edgeColor);
		PlaceQuad(*objects.edges[3],edgeCenter - right_ * horizontalOffset,halfThickness,params.halfHeight,edgeColor);

		// マークは枠の真ん中に、枠の縦幅に合わせた大きさで置く
		const float labelHalfHeight = params.halfHeight * kLabelHeightRate;
		PlaceQuad(*objects.label,frame.center + toPlayer * kLabelDepthOffset,labelHalfHeight / kLabelAspect,labelHalfHeight,WithAlpha(kWhite,alpha));
	}
}

// 枠の4つの角を画面上へ写し、それを囲む範囲を枠の画面上の範囲にする
void FrameChoice::UpdateScreenRects(const Params& params,const Vector3& cameraPosition,const Vector3& cameraForward,const Matrix4x4& viewProjection){
	const float screenWidth = static_cast<float>(WinAPI::kClientWidth);
	const float screenHeight = static_cast<float>(WinAPI::kClientHeight);
	for(Frame& frame : frames_){
		if(!FrameKind::IsValid(frame.kind)){
			continue;
		}
		// カメラの後ろにあるときは、画面上の範囲が求まらない
		frame.isOnScreen = Dot(frame.center - cameraPosition,cameraForward) > kMinForwardDistance;
		if(!frame.isOnScreen){
			continue;
		}
		const Vector3 corners[kEdgeCount] = {
			frame.center - right_ * params.halfWidth + kWorldUp * params.halfHeight,
			frame.center + right_ * params.halfWidth + kWorldUp * params.halfHeight,
			frame.center + right_ * params.halfWidth - kWorldUp * params.halfHeight,
			frame.center - right_ * params.halfWidth - kWorldUp * params.halfHeight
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

// 選んだ枠が広がる2Dの絵と、画面の縁・色づけのスプライトを置く
void FrameChoice::UpdateSprites(const Params& params){
	const float screenWidth = static_cast<float>(WinAPI::kClientWidth);
	const float screenHeight = static_cast<float>(WinAPI::kClientHeight);
	const Vector2 screenMin = {0.0f, 0.0f};
	const Vector2 screenMax = {screenWidth, screenHeight};
	isChosenSpriteVisible_ = false;
	isBorderVisible_ = false;
	float tintAlpha = 0.0f;

	// 選んだ枠は、選んだときの画面上の範囲から画面いっぱいへ広げ、縁を画面の縁の太さへ細くし、中の塗りとマークを消していく
	if(state_ == State::Expanding && chosenIndex_ >= 0){
		const float expandRate = (params.expandDuration > 0.0f)?Easing::EaseOutCubic((std::min)(stateTimer_ / params.expandDuration,1.0f)):1.0f;
		const Vector4& color = FrameKind::kColors[frames_[chosenIndex_].kind];
		const Vector2 rectMin = {Lerp(expandStartMin_.x,screenMin.x,expandRate), Lerp(expandStartMin_.y,screenMin.y,expandRate)};
		const Vector2 rectMax = {Lerp(expandStartMax_.x,screenMax.x,expandRate), Lerp(expandStartMax_.y,screenMax.y,expandRate)};
		const float rectWidth = rectMax.x - rectMin.x;
		const float startThickness = (expandStartMax_.y - expandStartMin_.y) * kScreenEdgeThicknessRate;
		const float contentAlpha = 1.0f - expandRate;
		FrameSprites& sprites = frameSprites_[chosenIndex_];

		PlaceSprite(*sprites.fill,rectMin,{rectWidth, rectMax.y - rectMin.y},WithAlpha(color,kFillAlpha * contentAlpha));
		LayoutEdges(sprites.edges,rectMin,rectMax,Lerp(startThickness,params.borderThickness,expandRate),1.0f,color);
		const float labelHeight = (rectMax.y - rectMin.y) * kLabelHeightRate;
		Sprite& label = *sprites.labels[frames_[chosenIndex_].kind];
		label.SetPosition({(rectMin.x + rectMax.x) * kCenterAnchor.x, (rectMin.y + rectMax.y) * kCenterAnchor.y});
		label.SetSize({labelHeight / kLabelAspect, labelHeight});
		label.SetColor(WithAlpha(kWhite,contentAlpha));
		label.Update();
		isChosenSpriteVisible_ = true;

		// 広がるのに合わせて、画面全体をその枠の色に色づけていく
		tintAlpha = params.tintAlpha * expandRate;
	}

	// 選んだ枠の力が付いている間は、画面のまわりに枠の色の枠を出し、右下の札のゲージで力の残り時間を見せる
	// 枠は少し大きくから画面の大きさへ縮めてはめ込み、札は右の外から滑り込ませる。残りが少なくなったら両方を点滅させる
	float borderAlpha = 0.0f;
	float borderScale = 1.0f;
	float tagSlide = 0.0f;
	float remainingRate = 0.0f;
	float borderWhiteRate = 0.0f;
	borderKind_ = FrameKind::kNone;
	if(state_ == State::Active && FrameKind::IsValid(playerKind_)){
		remainingRate = (params.activeDuration > 0.0f)?std::clamp(1.0f - powerTimer_ / params.activeDuration,0.0f,1.0f):0.0f;
		const float appearRate = Easing::EaseOutCubic((std::min)(stateTimer_ / kBorderAppearDuration,1.0f));
		borderScale = Lerp(kBorderAppearScale,1.0f,appearRate);
		tagSlide = kTagSlideDistance * (1.0f - appearRate);
		borderAlpha = appearRate;
		if(params.activeDuration - powerTimer_ < kWarnDuration){
			borderAlpha *= Lerp(kWarnMinAlpha,1.0f,(1.0f + std::cos(powerTimer_ * kWarnBlinkSpeed)) * kHalf);
		}
		borderKind_ = playerKind_;
		tintAlpha = params.tintAlpha;
	}
	// 力が消えたら、枠と札も色づきと一緒に薄くしていく(ゲージは空のまま)
	if(state_ == State::Ending && chosenIndex_ >= 0 && params.endDuration > 0.0f){
		borderAlpha = (std::max)(1.0f - stateTimer_ / params.endDuration,0.0f);
		borderKind_ = frames_[chosenIndex_].kind;
	}
	// ステージが終わって力を消すときは、枠を白く光らせてから外へ広げながら薄くし、札はゲージを空にしながら右へ抜けさせる
	if(state_ == State::Releasing && FrameKind::IsValid(releaseKind_)){
		const float releaseRate = (std::min)(stateTimer_ / kReleaseDuration,1.0f);
		const float burstRate = Easing::EaseOutCubic(releaseRate);
		borderScale = Lerp(1.0f,kReleaseScale,burstRate);
		borderAlpha = 1.0f - releaseRate;
		borderWhiteRate = kReleaseFlashRate * (1.0f - burstRate);
		tagSlide = kTagSlideDistance * Easing::EaseInCubic(releaseRate);
		remainingRate = releaseRemainingRate_ * (1.0f - burstRate);
		borderKind_ = releaseKind_;
		tintAlpha = params.tintAlpha * (1.0f - releaseRate);
	}
	isBorderVisible_ = borderAlpha > 0.0f && FrameKind::IsValid(borderKind_);
	if(isBorderVisible_){
		const Vector4 borderColor = WithAlpha(LerpColor(FrameKind::kColors[borderKind_],kWhite,borderWhiteRate),borderAlpha);
		borderFrame_->SetPosition({screenWidth * kCenterAnchor.x, screenHeight * kCenterAnchor.y});
		borderFrame_->SetSize({screenWidth * borderScale, screenHeight * borderScale});
		borderFrame_->SetColor(borderColor);
		borderFrame_->Update();

		const Vector2 tagLeftTop = {screenWidth - kTagMargin - kTagSize.x + tagSlide, screenHeight - kTagMargin - kTagSize.y};
		PlaceSprite(*tag_,tagLeftTop,kTagSize,borderColor);
		PlaceSprite(*tagGauge_,{tagLeftTop.x + kTagGaugeLeftTop.x, tagLeftTop.y + kTagGaugeLeftTop.y},{kTagGaugeSize.x * remainingRate, kTagGaugeSize.y},borderColor);
		Sprite& icon = *tagIcons_[borderKind_];
		icon.SetPosition({tagLeftTop.x + kTagIconCenter.x, tagLeftTop.y + kTagIconCenter.y});
		icon.SetSize({kTagIconSize, kTagIconSize});
		icon.SetColor(WithAlpha(kWhite,borderAlpha));
		icon.Update();
	}

	// 力が消えたら、色づきを薄くしていく
	if(state_ == State::Ending && chosenIndex_ >= 0){
		tintAlpha = (params.endDuration > 0.0f)?params.tintAlpha * (std::max)(1.0f - stateTimer_ / params.endDuration,0.0f):0.0f;
	}

	// 色づけの色は、選んだ枠の色にする
	isTintVisible_ = tintAlpha > 0.0f && chosenIndex_ >= 0;
	if(isTintVisible_){
		PlaceSprite(*tint_,screenMin,{screenWidth, screenHeight},WithAlpha(FrameKind::kColors[frames_[chosenIndex_].kind],tintAlpha));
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
			isEnemyPoweredPending_ = true;
		}
	}
	hasPower_ = true;
	powerTimer_ = 0.0f;
	isChosenPending_ = true;

	// 選んだときの枠の画面上の範囲から、2Dの絵で広げ始める(画面に映っていなかったときは、画面の真ん中から広げる)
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

// 枠を選ばないまま通り過ぎたときに、出した枠の力をすべて敵に付ける
// 枠は選ばれなかった枠と同じように消していく
void FrameChoice::GiveAllToEnemy(){
	ClearPowers();
	chosenIndex_ = -1;
	for(const Frame& frame : frames_){
		if(FrameKind::IsValid(frame.kind)){
			enemyKinds_[frame.kind] = true;
			isEnemyPoweredPending_ = true;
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
		// 消えきった辺は透明にして見えなくする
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

// 3Dの板を中心・半分の大きさ・色で置き、行列を更新する
// 板は -1〜1 の正方形なので、半分の大きさをそのまま拡大率にする
void FrameChoice::PlaceQuad(Obj3D& obj,const Vector3& center,float halfWidth,float halfHeight,const Vector4& color) const{
	obj.SetTranslate(center);
	obj.SetRotate({0.0f, yaw_, 0.0f});
	obj.SetScale({halfWidth, halfHeight, 1.0f});
	if(Model::Material* material = obj.GetMaterial()){
		material->color = color;
	}
	obj.Update();
}

// 3Dの板を今のカメラで描く
void FrameChoice::DrawQuad(Obj3D& obj){
	if(Camera* activeCamera = CameraManager::GetInstance()->GetActiveCamera()){
		obj.SetCamera(activeCamera);
	}
	obj.Draw();
}
