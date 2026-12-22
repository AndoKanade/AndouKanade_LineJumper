#pragma once

#include "BaseScene.h"
#include "MyMath.h"
#include <memory>
#include <string>

// --- 前方宣言 ---
namespace Engine{
	class Input;
	class Obj3dCommon;
	class SpriteCommon;
}
class ClearResultUI;

/// <summary>
/// クリア画面シーン
/// レールを最後まで進めてゲームをクリアした際に表示する
/// </summary>
class ClearScene : public BaseScene{
public:
	// --- コンストラクタ・デストラクタ ---
	ClearScene();
	~ClearScene() override;

	// --- BaseScene オーバーライド ---
	void Initialize(Engine::Obj3dCommon* object3dCommon,Engine::Input* input,Engine::SpriteCommon* spriteCommon) override;
	void Finalize() override;
	void Update() override;
	void Draw() override;

private:
	// --- メンバ変数：外部依存 (借りてくるもの) ---
	Engine::Obj3dCommon* object3dCommon_ = nullptr;
	Engine::Input* input_ = nullptr;
	Engine::SpriteCommon* spriteCommon_ = nullptr;

	// --- メンバ変数：内部リソース (所有するもの) ---
	// 「GAME CLEAR!」・結果のカウントアップ・ランクを順に見せる表示
	std::unique_ptr<ClearResultUI> resultUI_;

	// 1フレームの時間(秒)。フレームレートは TimeManager で60fpsに固定している
	static constexpr float kDeltaTime = 1.0f / 60.0f;
};
