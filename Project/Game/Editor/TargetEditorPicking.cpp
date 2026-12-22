#include "TargetEditor.h"
#include "ImGuiManager.h"
#include "imgui.h"
#include "EditorContext.h"
#include "EditorPicking.h"
#include <cmath>

using namespace Engine;

// TargetEditorのうち、Sceneビューでのマウス操作(的を掴む判定・ドラッグでの移動・スナップ)をまとめたファイル。マウスのレイの計算はEditorPicking.hの共通処理を使う

namespace{
	// 高さを保って動かすときのドラッグ面の法線(水平な面)
	constexpr Vector3 kHorizontalDragPlaneNormal = {0.0f, 1.0f, 0.0f};
}

// スナップがONなら、座標をグリッドに合わせる(高さを保つ移動中は高さはそのままにする)
Vector3 TargetEditor::ApplySnap(const Vector3& position,bool keepsHeight) const{
	if(!isSnapEnabled_ || snapSize_ < kMinSnapSize){
		return position;
	}

	Vector3 snapped = position;
	snapped.x = std::round(position.x / snapSize_) * snapSize_;
	snapped.z = std::round(position.z / snapSize_) * snapSize_;
	if(!keepsHeight){
		snapped.y = std::round(position.y / snapSize_) * snapSize_;
	}
	return snapped;
}

// レイに最も近い的のインデックスを求める(掴める距離に無ければ-1)
int TargetEditor::PickTargetIndex(const EditorPicking::PickRay& ray) const{
	int bestIndex = -1;
	float bestDistanceAlongRay = 0.0f;

	for(size_t i = 0; i < targets_.size(); ++i){
		Vector3 toTarget = targets_[i].position - ray.origin;

		// レイ方向に対する射影距離。負ならカメラの後方にあるので対象外
		float distanceAlongRay = Dot(toTarget,ray.direction);
		if(distanceAlongRay < 0.0f){
			continue;
		}

		// レイ上の最近傍点と的との距離が掴める範囲に収まっているかを判定する
		Vector3 nearestOnRay = ray.origin + ray.direction * distanceAlongRay;
		if(Distance(nearestOnRay,targets_[i].position) > kPickRadius){
			continue;
		}

		// 複数の的が重なって見えている場合は、手前にあるものを優先する
		if(bestIndex < 0 || distanceAlongRay < bestDistanceAlongRay){
			bestIndex = static_cast<int>(i);
			bestDistanceAlongRay = distanceAlongRay;
		}
	}

	return bestIndex;
}

// マウスドラッグによる的の移動処理
void TargetEditor::UpdateMouseDrag(){
#ifdef USE_IMGUI
	// 配置モードOFF、またはImGuiのウィジェットを操作中のときはドラッグ判定を行わない
	if(!isPlacementMode_ || ImGui::IsAnyItemActive()){
		isDragging_ = false;
		return;
	}

	// 左ボタンが離されていればドラッグ終了
	if(!ImGui::IsMouseDown(ImGuiMouseButton_Left)){
		isDragging_ = false;
	}

	EditorPicking::PickRay ray{};
	if(!EditorPicking::ComputeMouseRay(ray)){
		return;
	}

	// 左ボタンを押した瞬間、レイ上に的があれば掴む
	int grabIndex = -1;
	if(!isDragging_ && ImGui::IsMouseClicked(ImGuiMouseButton_Left)){
		int hitIndex = PickTargetIndex(ray);
		if(hitIndex < 0 && !ImGui::IsAnyItemHovered()){
			// 何も無い所(敵やレールの制御点を含む)をクリックしたら選択を解除する
			// 他のエディターの物を選んだ後に、Deleteキーなどで的を消してしまわないようにする
			selectedIndex_ = -1;
		}
		if(hitIndex >= 0){
			// 選んでいるエディターが掴んだことを伝え、後ろにある敵などのエディターへ切り替わらないようにする
			EditorContext::GetInstance()->ReportScenePick(kPanelName,Dot(targets_[hitIndex].position - ray.origin,ray.direction));
			grabIndex = hitIndex;
		}
	} else if(!isDragging_ && pendingPickIndex_ >= 0 && ImGui::IsMouseDown(ImGuiMouseButton_Left)){
		// 選んでいないときにクリックして切り替わった的は、ボタンを押したままならそのまま掴んで動かせるようにする
		grabIndex = pendingPickIndex_;
	}
	if(grabIndex >= 0){
		StartDrag(grabIndex,ray);
	}

	// ドラッグ中は、掴んだときの平面とレイの交点へ的を移動させる
	if(isDragging_ && selectedIndex_ >= 0 && selectedIndex_ < static_cast<int>(targets_.size())){
		Vector3 hitPos{};
		if(EditorPicking::IntersectRayPlane(ray,dragPlanePoint_,dragPlaneNormal_,hitPos)){
			Vector3 newPosition = ApplySnap(hitPos + dragOffset_,isDraggingKeepsHeight_);
			// 高さだけのドラッグでは、縦の面の上で横にずれた分は捨てて、掴んだときの水平位置に留める
			if(isDraggingHeightOnly_){
				newPosition.x = dragPlanePoint_.x;
				newPosition.z = dragPlanePoint_.z;
			}
			targets_[selectedIndex_].position = newPosition;
		}
	}
#endif
}

// 指定の的を掴んで、マウスドラッグでの移動を始める
void TargetEditor::StartDrag(int index,const EditorPicking::PickRay& ray){
#ifdef USE_IMGUI
	selectedIndex_ = index;
	isDragging_ = true;
	isDraggingHeightOnly_ = ImGui::GetIO().KeyShift;
	isDraggingKeepsHeight_ = keepsHeightWhileDragging_ && !isDraggingHeightOnly_;

	// 動かす面を決める
	// 高さだけ: カメラの方を向いた縦の面(レイ方向の水平成分を法線にする。真下を見ているときは画面に平行な面にする)
	// 高さを保つ: 水平な面 / それ以外: 掴んだ瞬間のレイ方向を法線とする面(画面に平行な移動になる)
	if(isDraggingHeightOnly_){
		Vector3 horizontalDirection = {ray.direction.x, 0.0f, ray.direction.z};
		dragPlaneNormal_ = (Length(horizontalDirection) > EditorPicking::kRayPlaneEpsilon)?Normalize(horizontalDirection):ray.direction;
	} else if(isDraggingKeepsHeight_){
		dragPlaneNormal_ = kHorizontalDragPlaneNormal;
	} else{
		dragPlaneNormal_ = ray.direction;
	}
	dragPlanePoint_ = targets_[index].position;

	// 掴んだ位置と的の座標とのずれを保持し、掴んだ瞬間に的が跳ばないようにする
	Vector3 hitPos{};
	if(EditorPicking::IntersectRayPlane(ray,dragPlanePoint_,dragPlaneNormal_,hitPos)){
		dragOffset_ = targets_[index].position - hitPos;
	} else{
		dragOffset_ = {0.0f, 0.0f, 0.0f};
	}
#else
	(void)index;
	(void)ray;
#endif
}

// 選んでいないときに、Sceneビューで的をクリックしたかを調べ、掴めたらTarget Editorへの切り替えの候補として報告する
void TargetEditor::ReportScenePickWhileInactive(){
#ifdef USE_IMGUI
	pendingPickIndex_ = -1;
	if(!isPlacementMode_ || ImGui::IsAnyItemActive() || ImGui::IsAnyItemHovered() || !ImGui::IsMouseClicked(ImGuiMouseButton_Left)){
		return;
	}

	EditorPicking::PickRay ray{};
	if(!EditorPicking::ComputeMouseRay(ray)){
		return;
	}
	int hitIndex = PickTargetIndex(ray);
	if(hitIndex < 0){
		return;
	}

	// 切り替わった次のフレームで、この的を選ぶ
	pendingPickIndex_ = hitIndex;
	EditorContext::GetInstance()->ReportScenePick(kPanelName,Dot(targets_[hitIndex].position - ray.origin,ray.direction));
#endif
}
