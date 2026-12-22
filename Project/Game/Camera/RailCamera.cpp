#include "RailCamera.h"
#include "CameraManager.h"
#include "Camera.h"
#include "Input.h"
#include "GlobalVariables.h"
#include "objects/StartPlatform.h"
#include <algorithm>
#include <cmath>

using namespace Engine;

namespace{
	// プレイ用カメラの名前
	const char* kDefaultCameraName = "default";

	// 回転行列でベクトルを回転させる(行ベクトル × 行列の順で掛ける)
	Vector3 RotateVector(const Vector3& v,const Matrix4x4& m){
		return {
			v.x * m.m[0][0] + v.y * m.m[1][0] + v.z * m.m[2][0],
			v.x * m.m[0][1] + v.y * m.m[1][1] + v.z * m.m[2][1],
			v.x * m.m[0][2] + v.y * m.m[1][2] + v.z * m.m[2][2]
		};
	}

	// 角度の差を -π〜π に収める(1周回った角度を逆回りで追いかけないようにする)
	float WrapAngle(float angle,float pi){
		const float twoPi = pi + pi;
		angle = std::fmod(angle + pi,twoPi);
		if(angle < 0.0f){
			angle += twoPi;
		}
		return angle - pi;
	}
}

RailCamera::RailCamera() = default;
RailCamera::~RailCamera() = default;

// 初期化処理
// ImGuiの "Global Variables" ウィンドウから実行中に編集・保存でき、外部ファイルの書き換えも自動反映される(ホットリロード)
void RailCamera::Initialize(const std::string& paramGroup){
	paramGroup_ = paramGroup;

	// 第3引数はデフォルト値。保存済みJSONがあればそちらが優先される(AddItemは未登録キーのみ追加)
	GlobalVariables* gv = GlobalVariables::GetInstance();
	gv->AddItem(paramGroup_,"cameraHeightOffset",kDefaultHeightOffset);
	gv->AddItem(paramGroup_,"cameraDistance",kDefaultDistance);                  // プレイヤーの後ろへ離す距離
	gv->AddItem(paramGroup_,"cameraFollowSharpness",kDefaultFollowSharpness);    // レールの向きへの追従の速さ
	gv->AddItem(paramGroup_,"cameraPitchFollowRate",kDefaultPitchFollowRate);           // レールの上下の傾きをカメラへ映す割合
	gv->AddItem(paramGroup_,"cameraPitchFollowSharpness",kDefaultPitchFollowSharpness); // 上下の向きの追従の速さ
	gv->AddItem(paramGroup_,"cameraTurnLeadRate",kDefaultTurnLeadRate);                 // 曲がり続けているときの先回りの強さ
	gv->AddItem(paramGroup_,"cameraTurnSpeedSmoothing",kDefaultTurnSpeedSmoothing);     // 曲がる速さをならす速さ
	// 照準(エイム)まわりの手触り調整用パラメータ(照準操作はマウスで行う)
	gv->AddItem(paramGroup_,"mouseSensitivity",kDefaultMouseSensitivity); // マウス1移動量あたりの回転量(ラジアン)
	gv->AddItem(paramGroup_,"aimPitchLimit",kDefaultAimPitchLimit);       // 上下の可動範囲(左右は360度振り向けるため制限しない)
	gv->AddItem(paramGroup_,"aimAssistAngle",kDefaultAimAssistAngle);       // エイム補正: 照準を寄せ始める角度(ラジアン。0で補正なし)
	gv->AddItem(paramGroup_,"aimAssistStrength",kDefaultAimAssistStrength); // エイム補正: 照準を寄せる強さ
	gv->AddItem(paramGroup_,"aimAssistRange",kDefaultAimAssistRange);       // エイム補正: 照準を寄せる相手を探す距離
}

// 照準オフセットを初期状態に戻す
void RailCamera::Reset(){
	aimYawOffset_ = 0.0f;
	aimPitchOffset_ = 0.0f;
	// リスタート直後に前回の向きから回り込まないよう、次の更新でレールの向きへそのまま合わせる
	isFollowSnapRequested_ = true;
}

// 照準オフセットを、見えている向きを変えずに0へ戻す
// 「追従中の向き + 照準オフセット」が変わらないよう、照準オフセットを追従中の向きへ足してから0にする
// 追従中の向きは毎フレーム基準の向きへ寄っていくため、カメラは振り向いていた向きからレールの正面へなめらかに回る
void RailCamera::RecenterAim(){
	followRotation_.x += aimPitchOffset_;
	followRotation_.y = WrapAngle(followRotation_.y + aimYawOffset_,kPi);
	aimYawOffset_ = 0.0f;
	aimPitchOffset_ = 0.0f;
}

// 照準を指定した点へ向ける
// 「追従中の向き + 照準オフセット」が変わらないよう、照準オフセットを変えた分を追従中の向きから引く
// 追従中の向きは毎フレーム基準の向きへ寄っていくため、カメラは今の向きから指定した点の方へなめらかに回る
void RailCamera::TurnAimToward(const Vector3& basePosition,const Vector3& baseRotation,const Vector3& target){
	GlobalVariables* gv = GlobalVariables::GetInstance();
	const float heightOffset = gv->GetFloatValue(paramGroup_,"cameraHeightOffset");
	const float aimPitchLimit = gv->GetFloatValue(paramGroup_,"aimPitchLimit");
	const float pitchFollowRate = gv->GetFloatValue(paramGroup_,"cameraPitchFollowRate");

	// カメラの回転の中心(基準位置より少し上)から、指定した点への向き
	float targetYaw = 0.0f;
	float targetPitch = 0.0f;
	if(!ComputeAimAngles(basePosition,heightOffset,target,targetYaw,targetPitch)){
		return;
	}

	// 基準の向きから見た、指定した点への照準オフセット
	// 上下は、追従の行き先(レールの傾きを割合で弱めた向き)から見たオフセットにする
	const float newYawOffset = WrapAngle(targetYaw - baseRotation.y,kPi);
	const float newPitchOffset = std::clamp(WrapAngle(targetPitch - baseRotation.x * pitchFollowRate,kPi),-aimPitchLimit,aimPitchLimit);

	followRotation_.y = WrapAngle(followRotation_.y - WrapAngle(newYawOffset - aimYawOffset_,kPi),kPi);
	followRotation_.x -= newPitchOffset - aimPitchOffset_;
	aimYawOffset_ = newYawOffset;
	aimPitchOffset_ = newPitchOffset;
}

// 照準を寄せる点を設定する
void RailCamera::SetAimAssistTarget(bool hasTarget,const Vector3& target){
	hasAimAssistTarget_ = hasTarget;
	aimAssistTarget_ = target;
}

// 照準を寄せ始める角度を取得
float RailCamera::GetAimAssistAngle() const{
	return GlobalVariables::GetInstance()->GetFloatValue(paramGroup_,"aimAssistAngle");
}

// 照準を寄せる相手を探す距離を取得
float RailCamera::GetAimAssistRange() const{
	return GlobalVariables::GetInstance()->GetFloatValue(paramGroup_,"aimAssistRange");
}

// カメラの回転の中心から指定した点を向く、左右・上下の向きを求める
bool RailCamera::ComputeAimAngles(const Vector3& basePosition,float heightOffset,const Vector3& target,float& outYaw,float& outPitch) const{
	const Vector3 toTarget = {target.x - basePosition.x, target.y - (basePosition.y + heightOffset), target.z - basePosition.z};
	const float distance = Length(toTarget);
	if(distance < kMinAimTargetDistance){
		return false;
	}
	outYaw = std::atan2(toTarget.x,toTarget.z);
	outPitch = -std::asin(std::clamp(toTarget.y / distance,-1.0f,1.0f));
	return true;
}

// 照準を寄せる点があれば、照準オフセットをその点へ寄せる
// 今の向き(追従させた向き + 照準オフセット)と、その点を向く向きのずれを、指数的に縮める
// 寄せる強さは、ずれが寄せ始める角度に近いほど弱く(端では0)、真ん中に近いほど強くし、範囲に入った瞬間に急に引っ張られたように感じないようにする
void RailCamera::ApplyAimAssist(const Vector3& basePosition,float heightOffset,float aimPitchLimit,float deltaTime){
	GlobalVariables* gv = GlobalVariables::GetInstance();
	const float assistAngle = gv->GetFloatValue(paramGroup_,"aimAssistAngle");
	const float assistStrength = gv->GetFloatValue(paramGroup_,"aimAssistStrength");
	if(assistAngle <= 0.0f){
		return;
	}

	float targetYaw = 0.0f;
	float targetPitch = 0.0f;
	if(!ComputeAimAngles(basePosition,heightOffset,aimAssistTarget_,targetYaw,targetPitch)){
		return;
	}
	const float yawError = WrapAngle(targetYaw - (followRotation_.y + aimYawOffset_),kPi);
	const float pitchError = targetPitch - (followRotation_.x + aimPitchOffset_);
	const float angleError = std::sqrt(yawError * yawError + pitchError * pitchError);
	if(angleError >= assistAngle){
		return;
	}

	const float pullSharpness = assistStrength * (1.0f - angleError / assistAngle);
	const float pullRate = 1.0f - std::exp(-pullSharpness * deltaTime);
	aimYawOffset_ = WrapAngle(aimYawOffset_ + yawError * pullRate,kPi);
	aimPitchOffset_ = std::clamp(aimPitchOffset_ + pitchError * pullRate,-aimPitchLimit,aimPitchLimit);
}

// 更新処理
// プレイヤーの基準位置を回転の中心にし、カメラの向きの後ろ側へ離して置くことで、照準を動かすとプレイヤーの周りを回り込む
void RailCamera::Update(const Vector3& basePosition,const Vector3& baseRotation,bool isInputEnabled,Input* input,float deltaTime,float groundHeight,const StartPlatform* startPlatform){
	// 調整項目から最新の値を取得(ImGui編集/ホットリロードが即反映される)
	GlobalVariables* gv = GlobalVariables::GetInstance();
	float heightOffset = gv->GetFloatValue(paramGroup_,"cameraHeightOffset");
	float distance = gv->GetFloatValue(paramGroup_,"cameraDistance");
	float followSharpness = gv->GetFloatValue(paramGroup_,"cameraFollowSharpness");
	float mouseSensitivity = gv->GetFloatValue(paramGroup_,"mouseSensitivity");
	float aimPitchLimit = gv->GetFloatValue(paramGroup_,"aimPitchLimit");
	float pitchFollowRate = gv->GetFloatValue(paramGroup_,"cameraPitchFollowRate");
	float pitchFollowSharpness = gv->GetFloatValue(paramGroup_,"cameraPitchFollowSharpness");
	float turnLeadRate = gv->GetFloatValue(paramGroup_,"cameraTurnLeadRate");
	float turnSpeedSmoothing = gv->GetFloatValue(paramGroup_,"cameraTurnSpeedSmoothing");

	// プレイヤー入力で照準(カメラの向き)をレールの向きに上乗せする
	// Edit中・開始演出中は入力を受け付けない(ゲームは静止)
	if(isInputEnabled && input){
		aimYawOffset_ += input->GetMouseDeltaX() * mouseSensitivity;
		aimPitchOffset_ += input->GetMouseDeltaY() * mouseSensitivity;

		// 左右は360度振り向けるよう制限せず、回し続けても値が大きくなりすぎないよう -π〜π に収める
		aimYawOffset_ = WrapAngle(aimYawOffset_,kPi);

		// 上下は真上・真下を越えて画面が反転しないよう可動範囲でクランプする
		if(aimPitchOffset_ > aimPitchLimit) aimPitchOffset_ = aimPitchLimit;
		if(aimPitchOffset_ < -aimPitchLimit) aimPitchOffset_ = -aimPitchLimit;
	}

	// 上下は、レールの傾きをそのまま映すと上り・下りで画面が空・地面ばかりを向くため、割合で弱めた向きへ追従させる
	const float targetPitch = baseRotation.x * pitchFollowRate;

	// レールの向き(基準向き)へ少し遅れて追従させる
	// 経過時間に依存しない指数的な補間にして、フレームレートが変わっても追従の速さを同じにする
	if(isFollowSnapRequested_){
		followRotation_ = {targetPitch, baseRotation.y, baseRotation.z};
		prevBaseYaw_ = baseRotation.y;
		baseYawSpeed_ = 0.0f;
		isFollowSnapRequested_ = false;
	} else if(deltaTime > 0.0f){
		// 基準向きが左右へ曲がっている速さを求め、ならしておく
		// レールの乗り換えなどで向きが一瞬で切り替わったフレームは、曲がったのではないため含めない
		const float rawYawSpeed = WrapAngle(baseRotation.y - prevBaseYaw_,kPi) / deltaTime;
		prevBaseYaw_ = baseRotation.y;
		if(std::abs(rawYawSpeed) < kYawJumpSpeedThreshold){
			const float clampedYawSpeed = std::clamp(rawYawSpeed,-kMaxTurnLeadYawSpeed,kMaxTurnLeadYawSpeed);
			baseYawSpeed_ += (clampedYawSpeed - baseYawSpeed_) * (1.0f - std::exp(-turnSpeedSmoothing * deltaTime));
		}

		// 指数的な追従は、一定の速さで曲がり続けると「曲がる速さ / 追従の速さ」だけ遅れたままになり、らせんでは画面がカーブの外側を向き続ける
		// その分だけ行き先を曲がる向きへ先回りさせ、曲がり続けている間もレールの進む向きを映すようにする
		const float yawLead = (followSharpness > 0.0f)?baseYawSpeed_ / followSharpness * turnLeadRate:0.0f;

		float followRate = 1.0f - std::exp(-followSharpness * deltaTime);
		float pitchRate = 1.0f - std::exp(-pitchFollowSharpness * deltaTime);
		followRotation_.x += WrapAngle(targetPitch - followRotation_.x,kPi) * pitchRate;
		followRotation_.y += WrapAngle(baseRotation.y + yawLead - followRotation_.y,kPi) * followRate;
		followRotation_.z += WrapAngle(baseRotation.z - followRotation_.z,kPi) * followRate;
	}

	// レティクルを雑魚敵の近くへ持っていったときは、照準をその敵の中心へ寄せる(照準の入力を受け付けている間だけ)
	// 寄せる点は毎フレーム設定し直すため、使い終えたら忘れる
	if(isInputEnabled && hasAimAssistTarget_ && deltaTime > 0.0f){
		ApplyAimAssist(basePosition,heightOffset,aimPitchLimit,deltaTime);
	}
	hasAimAssistTarget_ = false;

	// 追従させた向き + 照準オフセットを最終的なカメラの向きとする
	rotation_ = {followRotation_.x + aimPitchOffset_, followRotation_.y + aimYawOffset_, followRotation_.z};

	// カメラの前方ベクトルを計算(rotation_ベースの回転行列を適用)
	Matrix4x4 rotateX = MakeRotateXMatrix(rotation_.x);
	Matrix4x4 rotateY = MakeRotateYMatrix(rotation_.y);
	Matrix4x4 rotateZ = MakeRotateZMatrix(rotation_.z);
	Matrix4x4 rotateMatrix = Multiply(Multiply(rotateX,rotateY),rotateZ);

	forward_ = RotateVector(kBaseForward,rotateMatrix);

	// カメラの右方向ベクトルをオフレール中のWASD移動に使用するため、前方ベクトルと同じ回転行列から算出する
	right_ = RotateVector(kBaseRight,rotateMatrix);

	// 三人称視点用に、基準位置より少し上を回転の中心にして、カメラの向きの後ろ側へ離して置く
	const Vector3 pivot = basePosition + Vector3{0.0f, heightOffset, 0.0f};
	const Vector3 backward = -forward_;

	// 上を向いてカメラが下がったときに地面・台へめり込まないよう、回転の中心からカメラへのレイが最初に当たる距離まで寄せる
	// 面そのものではなく面から kCollisionRadius だけ離した位置で止め、近平面が面を越えないようにする
	float cameraDistance = distance;
	// 地面はカメラが下へ向かうときだけ当たる
	if(backward.y < 0.0f){
		float groundDistance = (pivot.y - (groundHeight + kCollisionRadius)) / -backward.y;
		cameraDistance = (std::min)(cameraDistance,(std::max)(groundDistance,0.0f));
	}
	if(startPlatform){
		cameraDistance = startPlatform->Raycast(pivot,backward,cameraDistance,kCollisionRadius);
	}

	position_ = pivot + backward * cameraDistance;

	if(Camera* mainCamera = CameraManager::GetInstance()->GetCamera(kDefaultCameraName)){
		mainCamera->SetTranslate(position_);
		mainCamera->SetRotate(rotation_);
	}
}
