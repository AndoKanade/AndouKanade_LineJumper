#include "TargetManager.h"
#include "PlayerBulletManager.h"
#include "Obj3D.h"
#include "Obj3DCommon.h"
#include "Model.h"
#include "ModelManager.h"
#include "CameraManager.h"
#include "Camera.h"
#include "GlobalVariables.h"
#include "ImGuiManager.h"
#include "EditorWidgets.h"
#include "EditorContext.h"
#include "Editor/TargetEditor.h"
#include "Easing.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

using namespace Engine;

namespace{
	// 的の表示に使用するモデル(スプラトゥーンの標的のような、同心円の模様の円盤)
	const std::string kTargetModelPath = "Bullseye/bullseye.obj";
	// 鍵の的の表示に使用するモデル(普通の的と同じ円盤に、水色の輪と鍵の絵の画像を貼ったもの。tools/generate_key_target_texture.py で画像を生成する)
	const std::string kKeyTargetModelPath = "Bullseye/keyTarget.obj";
}

TargetManager::TargetManager() = default;
TargetManager::~TargetManager() = default;

// 初期化処理
void TargetManager::Initialize(Obj3dCommon* objCommon,const std::string& paramGroup,int initialStageIndex){
	objCommon_ = objCommon;
	paramGroup_ = paramGroup;

	// 調整項目の登録(第3引数はデフォルト値。保存済みJSONがあればそちらが優先される)
	GlobalVariables::GetInstance()->AddItem(paramGroup_,"aimHitAngle",kDefaultAimHitAngle); // ヒット判定の許容角度

	ModelManager::GetInstance()->LoadModel(kTargetModelPath);
	ModelManager::GetInstance()->LoadModel(kKeyTargetModelPath);
	model_ = ModelManager::GetInstance()->FindModel(kTargetModelPath);

	// 的の配置エディターの生成と初期化(保存済みJSONがあればここで読み込まれる)
	editor_ = std::make_unique<TargetEditor>();
	editor_->Initialize(initialStageIndex);

#ifdef USE_IMGUI
	// Target Editorの選択中の的の編集欄に、生存フラグ(OFFで非表示、ONで復活)を出す
	// 追加・複製した直後は的のリストへの反映が次のSyncFromEditorになるため、範囲外なら何も出さない
	editor_->SetSelectedTargetExtraUI([this](int index){
		if(index < 0 || index >= static_cast<int>(targets_.size())){
			return;
		}
		ImGui::Checkbox("Alive",&targets_[index].isAlive);
	});
#endif

	// 配置エディターの内容をシーンの的リストへ反映する
	SyncFromEditor();
}

// 配置エディターの更新(配置モード中のドラッグ移動もここで処理される)
void TargetManager::UpdateEditor(){
	if(!editor_){
		return;
	}

	editor_->Update();
	// 編集結果(追加・削除・ドラッグ移動)をシーンの的リストへ反映する
	SyncFromEditor();
}

// 編集・プレイするステージを切り替える
void TargetManager::SetStageIndex(int stageIndex){
	if(!editor_){
		return;
	}

	editor_->SetStageIndex(stageIndex);
	// 的のリストを切り替えた先のステージの配置に合わせ、前のステージで壊した的の状態を持ち越さないよう、すべて生存状態に戻す
	SyncFromEditor();
	Reset();
}

// 配置エディターで「Focus」が押されていれば、選択中の的の位置を返す(1回読むと消える)
bool TargetManager::ConsumeFocusRequest(Vector3& outPosition){
	if(!editor_){
		return false;
	}
	return editor_->ConsumeFocusRequest(outPosition);
}

// 配置エディターの内容を的のリストに反映する
// 個数が変わったときだけ描画用オブジェクトを生成・削除し、毎フレームの生成を避ける
void TargetManager::SyncFromEditor(){
	if(!editor_){
		return;
	}

	size_t editorCount = static_cast<size_t>(editor_->GetTargetCount());

	// 足りない分の的を生成する(生成時のみモデルの初期化を行う)
	while(targets_.size() < editorCount){
		Target target;
		target.obj = std::make_unique<Obj3D>();
		target.obj->Initialize(objCommon_);
		target.obj->SetModel(kTargetModelPath);
		target.isKeyModel = false;
		target.isAlive = true;
		targets_.push_back(std::move(target));
	}

	// 多すぎる分の的を末尾から削除する
	while(targets_.size() > editorCount){
		targets_.pop_back();
	}

	// Editモード中だけ、配置エディターで選択中の的を色で目立たせる(Playモード中は普段の色に戻す)
	const int highlightIndex = EditorContext::GetInstance()->IsPlayMode()?-1:editor_->GetSelectedIndex();

	// 座標・壊すと出るレール・向きをエディターの配置内容で上書きし、鍵の的は鍵の絵のモデルにして普通の的と見分けられるようにする
	for(size_t i = 0; i < targets_.size(); ++i){
		Target& target = targets_[i];
		target.position = editor_->GetTargetPosition(static_cast<int>(i));
		target.unlockRailIndex = editor_->GetUnlockRailIndex(static_cast<int>(i));
		target.facesCamera = editor_->IsTargetFacingCamera(static_cast<int>(i));
		target.rotation = editor_->GetTargetRotation(static_cast<int>(i));

		// モデルは鍵の的かどうかが変わったときだけ差し替える(Target Editor で壊すと出るレールを変えたとき)
		const bool isKeyTarget = target.unlockRailIndex >= 0;
		if(target.isKeyModel != isKeyTarget){
			target.obj->SetModel(isKeyTarget?kKeyTargetModelPath:kTargetModelPath);
			target.isKeyModel = isKeyTarget;
		}

		// 模様は画像の色のまま出し、Editモードで選択中の的だけ色を掛けて目立たせる
		if(Model::Material* mat = target.obj->GetMaterial()){
			mat->color = (static_cast<int>(i) == highlightIndex)?kSelectedTargetColor:kNormalTargetColor;
		}
	}
}

// 的の当たり判定(画面中央固定のレティクル方式)
// レティクルは常に画面中央=カメラの前方ベクトル方向なので、
// 「カメラ→的」の方向とカメラ前方ベクトルのなす角が閾値以内なら狙えている(表示上のフィードバック用)
// 実際の命中判定は、発射した弾と的のモデルから求めた境界球が重なったかどうかで行う
bool TargetManager::Update(const Vector3& cameraPosition,const Vector3& cameraForward,const Vector3& muzzlePosition,PlayerBulletManager& bullets,float deltaTime){
	// 調整項目から最新の値を取得(ImGui編集/ホットリロードが即反映される)
	float aimHitAngle = GlobalVariables::GetInstance()->GetFloatValue(paramGroup_,"aimHitAngle");

	// 前回のUpdate()で壊れた的の記録を消してから、今回の判定を行う
	destroyedPositions_.clear();
	hasDestroyedKeyTarget_ = false;
	unlockedRails_.clear();

	// Editモードでは配置を見ながら編集するため、近づかなくても全部の的を出しておく
	const bool isPlayMode = EditorContext::GetInstance()->IsPlayMode();

	// 鍵の的は普通の的より大きくし、ゆっくり脈打たせて目を引く(動いているものは視界の端でも気づきやすい)
	keyPulseTimer_ += deltaTime;
	const float keyScaleRate = kKeyTargetScaleRate * (1.0f + kKeyPulseAmplitude * std::sin(keyPulseTimer_ * kKeyPulseSpeed));

	bool isAimingAtAnyTarget = false; // レティクル中心の色変えに使う
	for(auto& target : targets_){
		if(!target.isAlive) continue;

		Vector3 toTarget = target.position - cameraPosition;
		float distance = Length(toTarget);
		if(distance < kMinAimDistance) continue; // カメラと的が重なっている異常値は無視

		// カメラから決めた距離まで近づいたら現れさせる(鍵の的は目印を出す距離より遠くから出す)
		// 一度現れた的は、離れても消さない(やり直すと現れる前に戻る)
		if(!target.isAppeared){
			const float appearDistance = (target.unlockRailIndex >= 0)?kKeyTargetAppearDistance:kAppearDistance;
			if(!isPlayMode || distance <= appearDistance){
				target.isAppeared = true;
				// Editモードでは現れる動きを飛ばし、すぐに元の大きさで出す
				target.appearTimer = isPlayMode?0.0f:kAppearDuration;
			} else{
				continue;
			}
		}
		target.appearTimer = (std::min)(target.appearTimer + deltaTime,kAppearDuration);

		// レティクルで狙えていて、弾の届く距離にあるときだけ狙えているとする(遠くの的が大きくなって、撃てば当たると勘違いさせないようにする)
		// 届く距離は、レティクルの中心を赤くするかの判定と同じく、レティクルの線の上の的と同じ奥行きの点(弾を撃つ点)までの手元からの距離で測る
		const Vector3 shotPoint = cameraPosition + cameraForward * Dot(toTarget,cameraForward);
		const bool isInShotRange = Length(shotPoint - muzzlePosition) <= bullets.GetRange();
		float angle = AngleBetween(cameraForward,toTarget);
		bool isAimed = angle <= aimHitAngle && isInShotRange;
		if(isAimed){
			isAimingAtAnyTarget = true;
		}

		// 狙えているときは少し大きくして視覚的にフィードバック
		// 当たり判定は、狙えている・いないの大きさをそのまま使うため、判定より先に求めておく
		const float aimScale = isAimed?kAimedScale:kNormalScale;
		float scale = aimScale;
		if(target.unlockRailIndex >= 0){
			scale *= keyScaleRate;
		}

		// 見た目の大きさは、狙えている・いないの大きさへばねで追わせ、弾むように大きくなり、外れたら弾むように戻す
		const float scaleAcceleration = (aimScale - target.displayScale) * kAimScaleStiffness - target.displayScaleVelocity * kAimScaleDamping;
		target.displayScaleVelocity += scaleAcceleration * deltaTime;
		target.displayScale += target.displayScaleVelocity * deltaTime;

		// 的と生存している弾の境界球が重なっていればヒット
		// 的は描画用オブジェクトの行列がこの後で更新されるため、現在座標と、狙えている・いないの大きさから境界球を求める
		// (ばねで追わせている見た目の大きさ・現れるときの大きさは使わず、今までと同じ判定にする)
		if(model_ && bullets.CheckHit(model_->GetBoundingSphere(target.position,scale))){
			target.isAlive = false;

			// 破片・しぶき・閃光の演出と連鎖数の加算は呼び出し側で行うため、壊れた位置を記録しておく
			destroyedPositions_.push_back(target.position);
			if(target.unlockRailIndex >= 0){
				hasDestroyedKeyTarget_ = true;
				unlockedRails_.push_back({target.position, target.unlockRailIndex});
			}
			continue;
		}

		if(target.obj){
			if(target.facesCamera){
				// 円盤の模様の面(Z軸)をカメラへ向ける(Y軸回転で左右、X軸回転で上下を合わせる)
				Vector3 toCamera = Normalize(cameraPosition - target.position);
				float horizontalLength = std::sqrt(toCamera.x * toCamera.x + toCamera.z * toCamera.z);
				target.obj->SetRotate({std::atan2(-toCamera.y,horizontalLength), std::atan2(toCamera.x,toCamera.z), 0.0f});
			} else{
				// Target Editor で決めた向きで固定する
				target.obj->SetRotate(target.rotation);
			}

			// 見た目の大きさに、鍵の的の大きさ・脈打ちと、現れるときに 0 から弾んで大きくなる倍率を掛ける
			float visualScale = target.displayScale * Easing::EaseOutBack(target.appearTimer / kAppearDuration);
			if(target.unlockRailIndex >= 0){
				visualScale *= keyScaleRate;
			}
			target.obj->SetTranslate(target.position);
			target.obj->SetScale({visualScale, visualScale, visualScale});
			if(Camera* activeCamera = CameraManager::GetInstance()->GetActiveCamera()){
				target.obj->SetCamera(activeCamera);
			}
			target.obj->Update();
		}
	}

	return isAimingAtAnyTarget;
}

// レティクルで狙えている的のうち、カメラに一番近いものを探す
// 狙えているかは Update() の照準判定と同じく、「カメラ→的」の方向とカメラ前方ベクトルのなす角で決める
bool TargetManager::FindAimedTarget(const Vector3& cameraPosition,const Vector3& cameraForward,float minDistance,Vector3& outPosition,float& outDistance) const{
	float aimHitAngle = GlobalVariables::GetInstance()->GetFloatValue(paramGroup_,"aimHitAngle");

	bool isFound = false;
	for(const auto& target : targets_){
		// まだ現れていない的は見えないため狙わない
		if(!target.isAlive || !target.isAppeared) continue;

		Vector3 toTarget = target.position - cameraPosition;
		if(Length(toTarget) < kMinAimDistance) continue; // カメラと的が重なっている異常値は無視

		// 下限より手前の的(カメラとプレイヤーの間にある的など)は、手元から撃つと後ろへ飛んでしまうため狙わない
		float alongDistance = Dot(toTarget,cameraForward);
		if(alongDistance < minDistance) continue;

		// 狙えている的のうち、手前にあるものを優先する(奥の的を狙って手前の的に遮られないようにする)
		if(AngleBetween(cameraForward,toTarget) <= aimHitAngle && (!isFound || alongDistance < outDistance)){
			outPosition = target.position;
			outDistance = alongDistance;
			isFound = true;
		}
	}
	return isFound;
}

// 指定した的が生きていて、近づいて現れているか(範囲外の番号は false)
// まだ現れていない的は弾が当たらないため、サブウェポンの狙う的にも、進路の邪魔になる的にもしない
bool TargetManager::IsTargetShootable(int index) const{
	return index >= 0 && index < static_cast<int>(targets_.size()) && targets_[index].isAlive && targets_[index].isAppeared;
}

// 指定した的の、見た目が一番大きくなったときの当たり判定の半径
// 狙えているときの大きさに、鍵の的は脈打って一番ふくらんだときの倍率を掛けて、どの瞬間でも判定の球より小さくならないようにする
float TargetManager::GetTargetMaxHitRadius(int index) const{
	if(!model_){
		return 0.0f;
	}
	float scale = kAimedScale;
	if(targets_[index].unlockRailIndex >= 0){
		scale *= kKeyTargetScaleRate * (1.0f + kKeyPulseAmplitude);
	}
	return model_->GetBoundingSphere(targets_[index].position,scale).radius;
}

// サブウェポンの弾が着いた的を壊す
// 破片・しぶき・閃光の演出と連鎖数の加算は、弾が当たって壊れたときと同じく呼び出し側で行うため、壊れた位置を記録しておく
bool TargetManager::DestroyTarget(int index){
	if(!IsTargetShootable(index)){
		return false;
	}
	Target& target = targets_[index];
	target.isAlive = false;
	destroyedPositions_.push_back(target.position);
	if(target.unlockRailIndex >= 0){
		hasDestroyedKeyTarget_ = true;
		unlockedRails_.push_back({target.position, target.unlockRailIndex});
	}
	return true;
}

// 壊された的の数を数える
int TargetManager::GetDestroyedCount() const{
	int count = 0;
	for(const auto& target : targets_){
		if(!target.isAlive){
			++count;
		}
	}
	return count;
}

// すべての的を生存状態に戻す
// 近づいたら現れる動きも最初からにし、狙えたときの大きさも戻す
void TargetManager::Reset(){
	for(auto& target : targets_){
		target.isAlive = true;
		target.isAppeared = false;
		target.appearTimer = 0.0f;
		target.displayScale = kNormalScale;
		target.displayScaleVelocity = 0.0f;
	}
}

// 的ごとに生存しているかを、的のリストと同じ並びで取得する
std::vector<bool> TargetManager::GetAliveStates() const{
	std::vector<bool> aliveStates;
	aliveStates.reserve(targets_.size());
	for(const auto& target : targets_){
		aliveStates.push_back(target.isAlive);
	}
	return aliveStates;
}

// 的ごとの生存状態を、GetAliveStates()で取得した状態に戻す
// 取得した後に的の数が変わっていても範囲外を読まないよう、少ない方の数だけ戻す
void TargetManager::RestoreAliveStates(const std::vector<bool>& aliveStates){
	const size_t count = (std::min)(targets_.size(),aliveStates.size());
	for(size_t i = 0; i < count; ++i){
		targets_[i].isAlive = aliveStates[i];
	}
}

// 鍵の的が残っていて出ていないレールに true を入れる
// 範囲外のレールを指定した的は無視する
void TargetManager::FillLockedRails(std::vector<bool>& lockedRails) const{
	for(const auto& target : targets_){
		if(target.isAlive && target.unlockRailIndex >= 0 && target.unlockRailIndex < static_cast<int>(lockedRails.size())){
			lockedRails[target.unlockRailIndex] = true;
		}
	}
}

// 指定ステージの鍵の的がすべて残っているときに、出ていないレールに true を入れる
// 範囲外のステージ・レールの指定は無視する
void TargetManager::FillStageLockedRails(int stageIndex,std::vector<bool>& lockedRails) const{
	if(!editor_ || !StageInfo::IsValidStageIndex(stageIndex)){
		return;
	}
	for(const TargetEditor::TargetPoint& point : editor_->GetStageTargetPoints(stageIndex)){
		if(point.unlockRailIndex >= 0 && point.unlockRailIndex < static_cast<int>(lockedRails.size())){
			lockedRails[point.unlockRailIndex] = true;
		}
	}
}

// 生きている鍵の的のうち、指定した位置に一番近いものを探す
bool TargetManager::FindNearestKeyTarget(const Vector3& position,float maxDistance,Vector3& outPosition) const{
	bool isFound = false;
	float nearestDistance = maxDistance;
	for(const auto& target : targets_){
		// まだ現れていない鍵の的には目印・案内を出さない
		if(!target.isAlive || !target.isAppeared || target.unlockRailIndex < 0){
			continue;
		}
		const float distance = Length(target.position - position);
		if(distance <= nearestDistance){
			nearestDistance = distance;
			outPosition = target.position;
			isFound = true;
		}
	}
	return isFound;
}

// 指定したレールが、鍵の的を壊すと出るレールか
bool TargetManager::IsKeyRail(int railIndex) const{
	if(railIndex < 0){
		return false;
	}
	for(const auto& target : targets_){
		if(target.unlockRailIndex == railIndex){
			return true;
		}
	}
	return false;
}

// 生存していて、近づいて現れた的だけ描画する
void TargetManager::Draw(){
	for(auto& target : targets_){
		if(target.isAlive && target.isAppeared && target.obj){
			target.obj->Draw();
		}
	}
}

