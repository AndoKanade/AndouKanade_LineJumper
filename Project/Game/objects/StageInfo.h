#pragma once

#include <string>

/// <summary>
/// ステージの番号と、ステージごとのデータ(レール・的・敵)の置き場所
/// スタート台の正面の辺がステージ1、右の辺がステージ2、左の辺がステージ3、後ろの辺が最後のステージ(ステージ1〜3をすべてクリアすると出られる)。
/// 変わらない値だけを持つ。今のステージ・クリアしたステージなど、プレイ中に変わる値は StageProgress に持つ。
/// </summary>
struct StageInfo{
	// ステージの数(スタート台の4つの辺に1つずつ)
	static constexpr int kStageCount = 4;
	// 最後のステージ(後ろの辺。ほかのステージをすべてクリアすると出られる)
	static constexpr int kFinalStageIndex = kStageCount - 1;
	// 中ボスのいるステージ(左の辺のステージ3。ゴールのレールでは、ゴールの的の代わりに中ボスが先を飛ぶ)
	static constexpr int kMidBossStageIndex = 2;

	// ステージの番号を、画面に出す番号(1始まり)に直す
	static int ToStageNumber(int stageIndex){ return stageIndex + kStageNumberOffset; }

	// ステージのデータを置くフォルダ(resource/stage/stage1/ など)
	static std::string GetStageDirectory(int stageIndex){
		return kStageRootDirectory + "stage" + std::to_string(ToStageNumber(stageIndex)) + "/";
	}

	// エディターの一覧に出すステージ名(どの辺から出るステージか分かるようにする)
	static const char* GetStageLabel(int stageIndex){
		if(stageIndex < 0 || stageIndex >= kStageCount){
			return kUnknownStageLabel;
		}
		return kStageLabels[stageIndex];
	}

	// ステージの番号が範囲内か
	static bool IsValidStageIndex(int stageIndex){ return stageIndex >= 0 && stageIndex < kStageCount; }

private:
	// 0始まりの番号と、画面に出す1始まりの番号の差
	static constexpr int kStageNumberOffset = 1;
	// ステージごとのフォルダを置く場所(resource配下の相対パス)
	inline static const std::string kStageRootDirectory = "resource/stage/";
	// エディターの一覧に出すステージ名(並びはステージの番号と同じ)
	static constexpr const char* kStageLabels[kStageCount] = {
		"Stage 1 (Front)",
		"Stage 2 (Right)",
		"Stage 3 (Left)",
		"Stage 4 (Final / Back)",
	};
	// 範囲外のステージを指定されたときの名前
	static constexpr const char* kUnknownStageLabel = "Unknown Stage";
};
