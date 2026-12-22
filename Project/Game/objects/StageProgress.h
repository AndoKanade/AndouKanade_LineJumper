#pragma once

#include "objects/StageInfo.h"
#include <array>

/// <summary>
/// ステージの進み具合(今のステージ・クリアしたステージ・プレイ会用の設定)
/// シーンは切り替えのたびに作り直されるため、GameContext に入れてシーンをまたいで残す。
/// </summary>
struct StageProgress{
	// 今編集・プレイしているステージ(0始まり)
	int currentStageIndex = 0;
	// ステージごとに、ゴールの的を壊してクリアしたか(並びはステージの番号と同じ。ゲームオーバーからのコンティニューでは残す)
	std::array<bool,StageInfo::kStageCount> clearedStages = {};

	// プレイ会用の設定か(ボス戦の最後のステージだけを遊べないようにし、ステージ1〜3を遊べるようにする。それ以外の流れは設定していないときと同じ)
	// GameScene が調整項目(GameScene グループの playSessionMode)の値を毎フレーム書き込む
	bool isPlaySessionMode = false;

	// プレイ会用の設定で閉じているステージか(最後のステージだけ。ステージ1〜3をクリアして通路の壁が壊れた後も開けられない)
	bool IsClosedForPlaySession(int stageIndex) const{
		return isPlaySessionMode && stageIndex == StageInfo::kFinalStageIndex;
	}

	// 最後のステージに出られるか(ほかのステージをすべてクリアしたか)
	bool IsFinalStageUnlocked() const{
		for(int i = 0; i < StageInfo::kFinalStageIndex; ++i){
			if(!clearedStages[i]){
				return false;
			}
		}
		return true;
	}

	// 指定したステージを選べるか(最後のステージは、ほかのステージをすべてクリアするまで選べない。プレイ会用の設定では最後のステージは選べない)
	bool IsStageSelectable(int stageIndex) const{
		if(!StageInfo::IsValidStageIndex(stageIndex)){
			return false;
		}
		if(IsClosedForPlaySession(stageIndex)){
			return false;
		}
		return stageIndex != StageInfo::kFinalStageIndex || IsFinalStageUnlocked();
	}

	// クリアしたステージをすべて忘れる(タイトルから新しく始めるときに呼ぶ)
	void Reset(){ clearedStages.fill(false); }
};
