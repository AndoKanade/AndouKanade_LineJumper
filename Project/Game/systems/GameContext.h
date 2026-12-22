#pragma once

#include "objects/ContinuePoint.h"
#include "objects/StageProgress.h"
#include "objects/StageResult.h"

/// <summary>
/// シーンをまたいで残す値をまとめたもの
/// シーンは切り替えのたびに作り直されるため、SceneManager が1つだけ持ち、作り直したシーンへ BaseScene::SetGameContext() で渡す。
/// </summary>
struct GameContext{
	StageProgress stageProgress; // ステージの進み具合(今のステージ・クリアしたステージ)
	StageResult stageResult;     // クリア画面へ渡すプレイの結果
	ContinuePoint continuePoint; // ゲームオーバー画面でコンティニューを選んだときに再開する位置
};
