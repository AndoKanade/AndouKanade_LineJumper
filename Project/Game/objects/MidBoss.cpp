#include "MidBoss.h"
#include "PlayerBulletManager.h"
#include "Obj3D.h"
#include "Obj3dCommon.h"
#include "ModelManager.h"
#include "CameraManager.h"
#include "Camera.h"
#include "GlobalVariables.h"
#include "InkEffectManager.h"
#include "Editor/RailEditor.h"
#include <algorithm>
#include <cmath>

namespace{
	// 中ボスの表示に使用するモデル(最後のステージのボスと同じ仮のモデルを、小さくして色を変えて使う)
	// 体力に合わせて変わる色を掛けるため、体は白にしている
	const std::string kMidBossModelPath = "Boss/boss.obj";
	// 調整項目を登録するGlobalVariablesのグループ名(resource/GlobalVariables/MidBoss.json に保存される)
	const char* kMidBossGroup = "MidBoss";
	// 調整項目名(体力の最大値・プレイヤーより先を飛ぶ距離・レールからの高さ・表示スケール)
	const char* kMaxHpKey = "maxHp";
	const char* kAheadDistanceKey = "aheadDistance";
	const char* kHeightKey = "height";
	const char* kScaleKey = "scale";
	// 調整項目名(攻撃の間隔・弾の速さ・連射の弾数と間隔・扇状の弾の弾数と角度・追尾弾の速さと曲がりやすさ・先読みの強さ)
	const char* kAttackIntervalKey = "attackInterval";
	const char* kBulletSpeedKey = "bulletSpeed";
	const char* kBurstCountKey = "burstCount";
	const char* kBurstIntervalKey = "burstInterval";
	const char* kFanCountKey = "fanCount";
	const char* kFanAngleKey = "fanAngle";
	const char* kHomingSpeedKey = "homingSpeed";
	const char* kHomingTurnRateKey = "homingTurnRate";
	const char* kLeadRateKey = "leadRate";
	// 調整項目名(先読みの連射・扇状の弾の1発のダメージと、追尾弾のダメージ)
	const char* kBulletDamageKey = "bulletDamage";
	const char* kHomingDamageKey = "homingDamage";
	// 調整項目名(弾を撃つ前の予備動作の時間)
	const char* kTelegraphTimeKey = "telegraphTime";
}

MidBoss::MidBoss() = default;
MidBoss::~MidBoss() = default;

// 初期化処理
void MidBoss::Initialize(Obj3dCommon* objCommon){
	// 調整項目の登録(第3引数はデフォルト値。保存済みJSONがあればそちらが優先される)
	GlobalVariables* gv = GlobalVariables::GetInstance();
	gv->CreateGroup(kMidBossGroup);
	gv->AddItem(kMidBossGroup,kMaxHpKey,static_cast<int32_t>(kDefaultMaxHp));
	gv->AddItem(kMidBossGroup,kAheadDistanceKey,kDefaultAheadDistance);
	gv->AddItem(kMidBossGroup,kHeightKey,kDefaultHeight);
	gv->AddItem(kMidBossGroup,kScaleKey,kDefaultScale);
	gv->AddItem(kMidBossGroup,kAttackIntervalKey,kDefaultAttackInterval);
	gv->AddItem(kMidBossGroup,kBulletSpeedKey,kDefaultBulletSpeed);
	gv->AddItem(kMidBossGroup,kBurstCountKey,static_cast<int32_t>(kDefaultBurstCount));
	gv->AddItem(kMidBossGroup,kBurstIntervalKey,kDefaultBurstInterval);
	gv->AddItem(kMidBossGroup,kFanCountKey,static_cast<int32_t>(kDefaultFanCount));
	gv->AddItem(kMidBossGroup,kFanAngleKey,kDefaultFanAngle);
	gv->AddItem(kMidBossGroup,kHomingSpeedKey,kDefaultHomingSpeed);
	gv->AddItem(kMidBossGroup,kHomingTurnRateKey,kDefaultHomingTurnRate);
	gv->AddItem(kMidBossGroup,kLeadRateKey,kDefaultLeadRate);
	gv->AddItem(kMidBossGroup,kBulletDamageKey,kDefaultBulletDamage);
	gv->AddItem(kMidBossGroup,kHomingDamageKey,kDefaultHomingDamage);
	gv->AddItem(kMidBossGroup,kTelegraphTimeKey,kDefaultTelegraphTime);

	ModelManager::GetInstance()->LoadModel(kMidBossModelPath);

	obj_ = std::make_unique<Obj3D>();
	obj_->Initialize(objCommon);
	obj_->SetModel(kMidBossModelPath);

	// 弾の生成(雑魚敵・ボスと同じ使い回しの仕組みを使う。追尾弾の曲がりやすさは調整項目から毎フレーム渡す)
	EnemyBulletPool::Settings bulletSettings;
	bulletSettings.count = kMaxBulletCount;
	bulletSettings.scale = kBulletScale;
	bulletSettings.lifeTime = kBulletLifeTime;
	bulletSettings.homingTurnRate = kDefaultHomingTurnRate;
	bulletSettings.color = kBulletColor;
	bulletPool_.Initialize(objCommon,bulletSettings);

	Reset();
}

// 現れる前の状態(体力満タン・非表示・弾なし)に戻す
// 体力の最大値は、ImGuiで変えた値がやり直すたびに反映されるよう、ここで調整項目から読み直す
void MidBoss::Reset(){
	maxHp_ = (std::max)(static_cast<int>(GlobalVariables::GetInstance()->GetIntValue(kMidBossGroup,kMaxHpKey)),kMinMaxHp);
	hp_ = maxHp_;
	isAppeared_ = false;
	isDefeated_ = false;
	swayTimer_ = 0.0f;
	hitPunch_.Reset();
	if(Model::Material* mat = obj_->GetMaterial()){
		mat->color = kFullHpColor;
	}
	ResetAttack();
}

// 撃った弾を消して、攻撃を最初の待ち時間からやり直す
void MidBoss::ResetAttack(){
	bulletPool_.Clear();
	attackIndex_ = 0;
	attackTimer_ = GlobalVariables::GetInstance()->GetFloatValue(kMidBossGroup,kAttackIntervalKey);
	burstShotsLeft_ = 0;
	telegraphRate_ = 0.0f;
	chargeEmitTimer_ = 0.0f;
	// やり直しでプレイヤーの位置が飛ぶため、速さは次のフレームから求め直す
	playerVelocity_ = {0.0f, 0.0f, 0.0f};
	hasPreviousPlayerPosition_ = false;
}

// 先を飛ぶ位置・向き・攻撃の更新と、プレイヤーの弾との当たり判定
void MidBoss::Update(bool isMidBossStage,const RailEditor* railEditor,float playerRailT,bool isOnGoalRail,const Vector3& playerPosition,PlayerBulletManager& bullets,bool canBeHit,float deltaTime){
	isMidBossStage_ = isMidBossStage;
	if(!isMidBossStage_ || isDefeated_){
		return;
	}

	// プレイヤーがゴールのレールに乗ったら現れる
	if(isOnGoalRail){
		isAppeared_ = true;
	}
	if(!isAppeared_){
		return;
	}

	// 調整項目から最新の値を取得(ImGui編集/ホットリロードが即反映される)
	GlobalVariables* gv = GlobalVariables::GetInstance();
	scale_ = (std::max)(gv->GetFloatValue(kMidBossGroup,kScaleKey),kMinScale);

	// 撃った弾を進める(追尾弾はプレイヤーの方へ少しずつ向きを変える)
	bulletPool_.SetHomingTurnRate(gv->GetFloatValue(kMidBossGroup,kHomingTurnRateKey));
	bulletPool_.Update(playerPosition,deltaTime);

	// 先読みに使うプレイヤーの速さを求める
	UpdatePlayerVelocity(playerPosition,deltaTime);

	// ゴールのレールに乗っている間だけ、プレイヤーより先の位置を飛ばせる
	// 乗っていないとき(ゴールのレールから跳ねて落ちたときなど)は、別のレールの上へ移らないよう今の位置に留める
	if(isOnGoalRail){
		swayTimer_ += deltaTime;

		Vector3 forward;
		const Vector3 railPosition = ComputeAheadPosition(railEditor,playerRailT,forward);

		// 進行方向に対して直角な右方向へ左右に、真上へ上下に揺らし、逃げ回っているように見せて狙いにくくする
		const Vector3 right = Normalize(Cross(kWorldUp,forward));
		const float height = gv->GetFloatValue(kMidBossGroup,kHeightKey);
		const float sideOffset = std::sin(swayTimer_ * kSwaySideSpeed) * kSwaySideAmplitude;
		const float upOffset = height + std::sin(swayTimer_ * kSwayUpSpeed) * kSwayUpAmplitude;
		position_ = railPosition + right * sideOffset + kWorldUp * upOffset;
	}

	// 弾が当たったら体力を減らし、当たった位置に火花を出して効いていることを見せる
	// 同じフレームに何発当たっても1発ずつ判定し、当たった弾はすべて消す
	if(canBeHit){
		const Model::BoundingSphere hitSphere = GetHitSphere();
		while(hp_ > 0 && bullets.CheckHit(hitSphere)){
			hp_ -= bullets.ConsumeHitDamage();
			// 体を一瞬つぶして戻し、当たった手応えを見せる
			hitPunch_.Start();
			// 火花は、体の中心からプレイヤーの方へ向いた体の表面に出す(中心に出すと体に隠れて見えない)
			const Vector3 toPlayer = playerPosition - position_;
			const Vector3 sparkPosition = (Length(toPlayer) >= kMinFaceDistance)?position_ + Normalize(toPlayer) * hitSphere.radius:position_;
			// インクのしぶきも同じ位置から、プレイヤーの方へ跳ねさせる(重なっていて向きが定まらないときは真上へ跳ねさせる)
			const Vector3 splashDirection = (Length(toPlayer) >= kMinFaceDistance)?Normalize(toPlayer):kWorldUp;
			if(inkEffect_){
				inkEffect_->EmitSpark(sparkPosition);
				inkEffect_->EmitHitSplash(sparkPosition,splashDirection);
			}
		}
		if(hp_ <= 0){
			hp_ = 0;
			isDefeated_ = true;
			// 倒した後に残った弾でやられないよう、撃った弾を消して攻撃を止める
			ResetAttack();
			return;
		}
	}

	// プレイヤーがゴールのレールに乗っていて、プレイ可能な間だけ、決まった順番で攻撃する
	UpdateAttack(playerPosition,canBeHit && isOnGoalRail,deltaTime);

	// 予備動作の間は、周りから光の粒を体へ吸い込ませ、撃つ瞬間(攻撃の待ち時間が尽きる瞬間)に体へ届くようにする
	// 時間の刻みに関係なく同じ量になるよう、決まった間隔ごとに出す
	if(telegraphRate_ > 0.0f && inkEffect_){
		const float bodyRadius = GetHitSphere().radius;
		chargeEmitTimer_ += deltaTime;
		while(chargeEmitTimer_ >= kChargeEmitInterval){
			chargeEmitTimer_ -= kChargeEmitInterval;
			inkEffect_->EmitBossCharge(position_,bodyRadius,attackTimer_);
		}
	} else{
		chargeEmitTimer_ = 0.0f;
	}

	// 減った体力の割合に合わせて、満タンの色から残りわずかの色へ近づける
	if(Model::Material* mat = obj_->GetMaterial()){
		const float damageRate = 1.0f - static_cast<float>(hp_) / static_cast<float>(maxHp_);
		// 予備動作の間は、撃つ直前へ向けてだんだん白く光らせる(進み具合の2乗で、撃つ直前に一気に白くする)
		const float telegraphColorRate = kTelegraphColorRate * telegraphRate_ * telegraphRate_;
		mat->color = {
			Lerp(Lerp(kFullHpColor.x,kLowHpColor.x,damageRate),kTelegraphColor.x,telegraphColorRate),
			Lerp(Lerp(kFullHpColor.y,kLowHpColor.y,damageRate),kTelegraphColor.y,telegraphColorRate),
			Lerp(Lerp(kFullHpColor.z,kLowHpColor.z,damageRate),kTelegraphColor.z,telegraphColorRate),
			Lerp(Lerp(kFullHpColor.w,kLowHpColor.w,damageRate),kTelegraphColor.w,telegraphColorRate),
		};
	}

	// 一つ目のある正面(Z軸)を、Y軸回転でプレイヤーの方へ向ける(先を飛びながら後ろのプレイヤーを見る。体は直立させたままにする)
	const Vector3 toPlayerXZ = {playerPosition.x - position_.x, 0.0f, playerPosition.z - position_.z};
	if(Length(toPlayerXZ) >= kMinFaceDistance){
		obj_->SetRotate({0.0f, std::atan2(toPlayerXZ.x,toPlayerXZ.z), 0.0f});
	}
	obj_->SetTranslate(position_);
	// 予備動作の間は、撃つ直前へ向けて体をふくらませ、撃った瞬間に元の大きさへ戻す(当たり判定の大きさは変えない)
	const float visualScale = scale_ * (1.0f + kTelegraphScaleRate * telegraphRate_ * telegraphRate_);
	// 弾が当たった直後は、体を一瞬つぶして戻す(これも見た目だけで、当たり判定の大きさは変えない)
	hitPunch_.Update(deltaTime);
	obj_->SetScale({visualScale * hitPunch_.GetWidthRate(), visualScale * hitPunch_.GetHeightRate(), visualScale * hitPunch_.GetWidthRate()});
	if(Camera* activeCamera = CameraManager::GetInstance()->GetActiveCamera()){
		obj_->SetCamera(activeCamera);
	}
	obj_->Update();
}

// プレイヤーの進行度から、レールに沿って先を飛ぶ距離だけ先の位置と、そこでの進行方向を求める
// AdvanceTByDistance()は今の位置での進み具合で直線近似するため、長い距離を一度に進めると曲がったところでずれる
// そこで短い距離ずつ進め、実際に進んだ距離(前の位置との距離)を残りの距離から引いていく(ゴールの的と同じ求め方)
Vector3 MidBoss::ComputeAheadPosition(const RailEditor* railEditor,float playerRailT,Vector3& outForward) const{
	float remainingDistance = GlobalVariables::GetInstance()->GetFloatValue(kMidBossGroup,kAheadDistanceKey);
	float t = playerRailT;
	Vector3 position = railEditor->GetPositionOnRail(t);
	while(remainingDistance > 0.0f && t < kRailEndT){
		const float nextT = (std::min)(railEditor->AdvanceTByDistance(t,(std::min)(remainingDistance,kAheadStepDistance)),kRailEndT);
		const Vector3 nextPosition = railEditor->GetPositionOnRail(nextT);
		const float stepLength = Distance(position,nextPosition);
		if(nextT <= t || stepLength < kMinAheadStepLength){
			break;
		}
		remainingDistance -= stepLength;
		t = nextT;
		position = nextPosition;
	}

	outForward = railEditor->GetForwardOnRail(t);
	// 終点まで進んでも残った距離は、終点の進行方向へまっすぐ伸ばす
	if(remainingDistance > 0.0f && t >= kRailEndT){
		position += outForward * remainingDistance;
	}
	return position;
}

// プレイヤーの水平方向の速さを、前のフレームからの移動量で求める
// レールの上で跳ねている間の上下の動きは先読みに使わないため、水平方向だけを見る
void MidBoss::UpdatePlayerVelocity(const Vector3& playerPosition,float deltaTime){
	// 時間が止まっている間は速さを求められないため、前の値を残す
	if(deltaTime <= 0.0f){
		return;
	}

	if(hasPreviousPlayerPosition_){
		Vector3 velocity = (playerPosition - previousPlayerPosition_) * (1.0f / deltaTime);
		velocity.y = 0.0f;
		// やり直しなどで位置が飛んだフレームは、速さとして使わない
		playerVelocity_ = (Length(velocity) <= kMaxTrackedPlayerSpeed)?velocity:Vector3{0.0f, 0.0f, 0.0f};
	}
	previousPlayerPosition_ = playerPosition;
	hasPreviousPlayerPosition_ = true;
}

// 攻撃の待ち時間を進め、時間が来たら今の種類の攻撃を撃つ
// 1回の攻撃を終えるたびに次の種類へ進め、先読みの連射・扇状の弾・追尾弾を順番に使う
void MidBoss::UpdateAttack(const Vector3& playerPosition,bool canAttack,float deltaTime){
	GlobalVariables* gv = GlobalVariables::GetInstance();
	const float attackInterval = gv->GetFloatValue(kMidBossGroup,kAttackIntervalKey);

	// プレイヤーがゴールのレールに乗っていない間は撃たない。乗り直した直後にすぐ撃たれないよう、待ち時間を戻し、連射の途中も打ち切る
	if(!canAttack){
		attackTimer_ = attackInterval;
		burstShotsLeft_ = 0;
		telegraphRate_ = 0.0f;
		return;
	}

	attackTimer_ -= deltaTime;

	// 弾を撃つ前は、待ち時間の最後の telegraphTime 秒を予備動作にして、撃つタイミングを見せる
	// 連射の2発目以降(1発目の予備動作で足りる)では行わない
	const float telegraphTime = gv->GetFloatValue(kMidBossGroup,kTelegraphTimeKey);
	const bool telegraphs = burstShotsLeft_ <= 0 && telegraphTime > 0.0f;
	telegraphRate_ = telegraphs?std::clamp(1.0f - attackTimer_ / telegraphTime,0.0f,1.0f):0.0f;

	if(attackTimer_ > 0.0f){
		return;
	}
	// 撃った瞬間に、ふくらんだ体と色を元に戻す
	telegraphRate_ = 0.0f;

	const float bulletSpeed = (std::max)(gv->GetFloatValue(kMidBossGroup,kBulletSpeedKey),kMinBulletSpeed);
	const float bulletDamage = gv->GetFloatValue(kMidBossGroup,kBulletDamageKey);

	switch(kAttackOrder[attackIndex_ % kAttackOrderCount]){
	case AttackType::Fan:
	{
		// プレイヤーが進む先を中心に、左右へ角度をつけた弾を同時に撃つ
		// 中央の弾を基準(添字fanCount / 2)として、そこからのずれ分だけ角度をつける
		const int fanCount = (std::max)(static_cast<int>(gv->GetIntValue(kMidBossGroup,kFanCountKey)),kMinShotCount);
		const float fanAngle = gv->GetFloatValue(kMidBossGroup,kFanAngleKey);
		const Vector3 target = ComputeLeadTarget(playerPosition,bulletSpeed);
		const int centerIndex = fanCount / 2;
		for(int i = 0; i < fanCount; ++i){
			FireToward(target,static_cast<float>(i - centerIndex) * fanAngle,bulletSpeed,false,bulletDamage);
		}
		break;
	}
	case AttackType::Homing:
	{
		// 発射後もプレイヤーを追い続ける遅い弾を1発だけ撃つ(追いかけるため先読みはしない)
		const float homingSpeed = (std::max)(gv->GetFloatValue(kMidBossGroup,kHomingSpeedKey),kMinBulletSpeed);
		FireToward({playerPosition.x, playerPosition.y + kPlayerAimHeight, playerPosition.z},0.0f,homingSpeed,true,gv->GetFloatValue(kMidBossGroup,kHomingDamageKey));
		break;
	}
	case AttackType::Burst:
	default:
		// プレイヤーが進む先を狙った弾を、短い間隔で続けて撃つ(1発ごとに狙い直す)
		if(burstShotsLeft_ <= 0){
			burstShotsLeft_ = (std::max)(static_cast<int>(gv->GetIntValue(kMidBossGroup,kBurstCountKey)),kMinShotCount);
		}
		FireToward(ComputeLeadTarget(playerPosition,bulletSpeed),0.0f,bulletSpeed,false,bulletDamage);
		--burstShotsLeft_;
		// 連射の残りがあるときは、攻撃の種類を進めずに次の1発を待つ
		if(burstShotsLeft_ > 0){
			attackTimer_ = gv->GetFloatValue(kMidBossGroup,kBurstIntervalKey);
			return;
		}
		break;
	}

	// 次の攻撃へ切り替え、攻撃の間隔だけ待つ
	attackIndex_ = (attackIndex_ + 1) % kAttackOrderCount;
	attackTimer_ = attackInterval;
}

// 速さbulletSpeedの弾が届くころにプレイヤーがいる位置を求める
// プレイヤーは中ボスへ向かってレールを進んでいるため、撃った瞬間の位置を狙うと弾が届くころには先へ進んでいて後ろへ外れる。そこで進む先を狙う
// レールの上で跳ねると進む速さが落ちるため、跳ねれば先読みの弾を避けられる
Vector3 MidBoss::ComputeLeadTarget(const Vector3& playerPosition,float bulletSpeed) const{
	const Vector3 aimPosition = {playerPosition.x, playerPosition.y + kPlayerAimHeight, playerPosition.z};

	// 弾は体の表面から撃つため、体の半径の分だけ飛ぶ距離が短い
	const float travelDistance = (std::max)(Length(aimPosition - position_) - GetHitSphere().radius,0.0f);
	const float travelTime = travelDistance / bulletSpeed;
	const float leadRate = GlobalVariables::GetInstance()->GetFloatValue(kMidBossGroup,kLeadRateKey);
	return aimPosition + playerVelocity_ * (travelTime * leadRate);
}

// 体の表面から、狙う点へ向かう向きを左右にずらして弾を1発撃つ
void MidBoss::FireToward(const Vector3& target,float yawOffset,float speed,bool isHoming,float damage){
	const Vector3 toTarget = target - position_;
	if(Length(toTarget) < kMinFaceDistance){
		return; // 狙う点が中ボスの中心とほぼ同じ場合は方向が定まらないため撃たない
	}
	const Vector3 baseDirection = Normalize(toTarget);

	// Y軸回転でXZ平面上の向きだけを回す(上下の角度は狙う点への向きと同じにする)
	const float cosAngle = std::cos(yawOffset);
	const float sinAngle = std::sin(yawOffset);
	const Vector3 direction = {
		baseDirection.x * cosAngle + baseDirection.z * sinAngle,
		baseDirection.y,
		-baseDirection.x * sinAngle + baseDirection.z * cosAngle
	};

	// 体の中から出てくるように見えないよう、体の表面から撃つ
	bulletPool_.Fire(position_ + direction * GetHitSphere().radius,direction,speed,isHoming,damage);
}

// レティクルの方向が当たり判定の球を通っているかを調べる
bool MidBoss::FindAimed(const Vector3& cameraPosition,const Vector3& cameraForward,float minDistance,float& outDistance) const{
	if(!IsActive()){
		return false;
	}

	// 球の中心からカメラの前方の線へ下ろした垂線の足までの距離
	const Model::BoundingSphere sphere = GetHitSphere();
	const Vector3 toCenter = sphere.center - cameraPosition;
	const float alongDistance = Dot(toCenter,cameraForward);

	// 線と球の中心の距離が半径以内なら、線が球を通っている(平方のまま比べて平方根を省く)
	const float distanceSquaredToLine = Dot(toCenter,toCenter) - alongDistance * alongDistance;
	const float radiusSquared = sphere.radius * sphere.radius;
	if(distanceSquaredToLine > radiusSquared){
		return false;
	}

	// 体が大きいため、中心ではなく線が球に入る手前の面までの距離を返す(弾を体の表面へ向けて撃てるようにする)
	// 下限より手前にあるときは、手元から撃つと後ろへ飛んでしまうため狙わない
	const float surfaceDistance = alongDistance - std::sqrt(radiusSquared - distanceSquaredToLine);
	if(surfaceDistance < minDistance){
		return false;
	}
	outDistance = surfaceDistance;
	return true;
}

// 中ボスの弾とプレイヤーの当たり判定
float MidBoss::CheckHitToPlayer(const Model::BoundingSphere& playerSphere){
	float maxDamage = 0.0f;
	bulletPool_.CheckHitToPlayer(playerSphere,&maxDamage);
	return maxDamage;
}

// サブウェポン(Q)の弾が着いたときに体力を減らす
// 倒れたときの処理(攻撃を止める・倒された状態にする)はメインの弾と同じく Update() で行う
void MidBoss::TakeHit(int damage,const Vector3& hitDirection){
	if(!IsActive() || hp_ <= 0){
		return;
	}
	hp_ -= damage;
	// メインの弾が当たったときと同じく、体を一瞬つぶして戻し、当たった手応えを見せる
	hitPunch_.Start();
	// 火花としぶきは、弾が来た側の体の表面から出す(中心に出すと体に隠れて見えない)
	const Vector3 sparkPosition = position_ + hitDirection * GetHitSphere().radius;
	if(inkEffect_){
		inkEffect_->EmitSpark(sparkPosition);
		inkEffect_->EmitHitSplash(sparkPosition,hitDirection);
	}
}

// 当たり判定に使う、体の球をワールド座標系に置いた球を取得
// モデルの頂点から求めた境界球はとげの先まで含むため、体より大きくなり、体の外を通った弾まで当たってしまう
// そこで、モデルの体の球(中心は原点、半径はkModelBodyRadius)をそのまま使い、見た目の体に当たった弾だけを当てる(とげには当たらない)
Model::BoundingSphere MidBoss::GetHitSphere() const{
	return {position_, kModelBodyRadius * scale_};
}

// 中ボスのいるステージで、現れていて、まだ倒されていないときに本体を描画し、撃った弾を描画する
// 倒した瞬間に GameScene がゴールの的と同じ大きな破片を出すため、倒した後は体を描かない
void MidBoss::Draw(){
	if(IsActive()){
		obj_->Draw();
	}
	if(isMidBossStage_){
		bulletPool_.Draw();
	}
}
