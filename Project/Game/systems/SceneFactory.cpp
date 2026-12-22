#include "SceneFactory.h"

// --- 生成対象のシーンヘッダー ---
// std::make_uniqueで生成するため、前方宣言ではなくクラスの定義を読み込む
#include "GameScene.h"
#include "ClearScene.h"
#include "GameOverScene.h"

// std::make_unique用
#include <memory>

// シーン生成処理
std::unique_ptr<BaseScene> SceneFactory::CreateScene(const std::string& sceneName){

	// 1. ゲームプレイ画面(タイトル表示もこのシーン内の開始演出で行う)
	if(sceneName == "GAME"){
		return std::make_unique<GameScene>();
	}

	// 2. クリア画面
	if(sceneName == "CLEAR"){
		return std::make_unique<ClearScene>();
	}

	// 3. ゲームオーバー画面
	if(sceneName == "GAMEOVER"){
		return std::make_unique<GameOverScene>();
	}

	// 4. 該当するシーン名がない場合
	// 予期せぬ文字列が来た場合は nullptr を返してエラー扱いにする
	return nullptr;
}