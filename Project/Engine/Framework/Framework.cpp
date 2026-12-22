#include "Framework.h"
#include "Logger.h"
#include "SceneManager.h" 
#include "SrvManager.h"
#include "ImGuiManager.h"
#include "SoundManager.h"
#include "CameraManager.h"
#include "PaintManager.h"
#include "TextureManager.h"
#include "ModelManager.h"
#include "TimeManager.h"
#include "SpriteCommon.h"
#include "Obj3DCommon.h"
#include "AbstractSceneFactory.h"
#include "GlobalVariables.h"
#include "EditorContext.h"
#include "EditorWidgets.h"
#include "imgui.h"

namespace Engine{

void Framework::Initialize(){
	// 1. 基盤の初期化（ハードウェア/OSとのやり取り）
	// クラッシュ時のダンプファイル出力設定
	SetUnhandledExceptionFilter(Logger::ExportDump);

	// WinAPIの初期化
	// ウィンドウサイズは kClientWidth/kClientHeight に一元化(スワップチェーン等と必ず一致させるため)
	winApi_ = std::make_unique<WinAPI>();
	winApi_->Initialize(L"ラインジャンパー",WinAPI::kClientWidth,WinAPI::kClientHeight);

	// DirectXの初期化
	dxCommon_ = std::make_unique<DXCommon>();
	dxCommon_->Initialize(winApi_.get());

	// 入力システムの初期化
	input_ = std::make_unique<Input>();
	input_->Initialize(winApi_.get());

	// 2. ゲーム固有システムの初期化
	InitializeGameSystems();

	// 3. 描画共通設定の初期化
	spriteCommon_ = std::make_unique<SpriteCommon>();
	spriteCommon_->Initialize(dxCommon_.get());

	object3dCommon_ = std::make_unique<Obj3dCommon>();
	object3dCommon_->Initialize(dxCommon_.get());

	// 4. 調整項目(GlobalVariables)の読み込み
	// シーンがデフォルト値を登録(AddItem)する前に読み込んでおくことで、
	// 保存済みの値がデフォルト値で上書きされないようにする
	GlobalVariables::GetInstance()->LoadFiles();
}

void Framework::Update(){
	// --- ウィンドウメッセージ処理 ---
	// ウィンドウが閉じられたら終了リクエストを送る
	if(winApi_->ProcessMessage()){
		endRequest_ = true;
	}

	// --- 入力情報の更新 ---
	input_->Update();

	// ESC キーによる終了の受け付け(継承先で終了確認メニューを出す)。止めると返したら、このフレームはシーンを更新しない
	const bool isScenePaused = UpdateQuitRequest();

	// --- サウンドの更新 ---
	// 出力デバイスが失われていたら、シーンが音を鳴らす前に作り直しておく
	SoundManager::GetInstance()->Update();

	// F2キーでPlay/Stopを切り替える
	// Editモードの画面はImGuiで出すため、ImGuiが無い構成(Release)では切り替えると操作できなくなる。そのため受け付けない
#ifdef USE_IMGUI
	if(input_->TriggerKey(DIK_F2)){
		EditorContext::GetInstance()->TogglePlayMode();
	}
#endif

	// --- ImGui 受付開始 ---
	// シーンの更新中にImGuiのUIを組み立てるため、シーン更新より前に Begin() を呼び出す
#ifdef USE_IMGUI
	ImGuiManager::GetInstance()->Begin();

	// 調整項目のホットリロード監視 + 編集UI(ImGui有効時のみ)
	GlobalVariables::GetInstance()->Update();

	// エディタの固定タイルレイアウト。ツールバーは常時、中央Sceneパネルは編集モードのみ。
	{
		EditorContext* ec = EditorContext::GetInstance();
		EditorWidgets::Layout layout = EditorWidgets::ComputeLayout();

		// --- 上部ツールバー(Play/Stop) 両モードで表示 ---
		EditorWidgets::BeginFixedPanel(EditorWidgets::kToolbarPanelName,layout.toolbar,ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoScrollbar);
		if(ec->IsPlayMode()){
			if(ImGui::Button("Stop")){ ec->SetPlayMode(false); }
			ImGui::SameLine();
			ImGui::TextDisabled("PLAY MODE");
		} else{
			if(ImGui::Button("Play")){ ec->SetPlayMode(true); }
			ImGui::SameLine();
			ImGui::TextDisabled("EDIT MODE");
		}

		// --- サウンドのミュート切り替え 両モードで表示 ---
		ImGui::SameLine();
		bool isMuted = SoundManager::GetInstance()->IsMuted();
		if(ImGui::Checkbox("Mute",&isMuted)){
			SoundManager::GetInstance()->SetMute(isMuted);
		}
		ImGui::End();

		// --- 中央 Scene パネル(背景透過)。内側領域をゲームのビューポートとして記録する ---
		if(!ec->IsPlayMode()){
			EditorWidgets::BeginFixedPanel("Scene",layout.sceneView,ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
			// Begin直後のカーソル位置=内側左上(スクリーン座標)、残り領域=内側サイズ
			ImVec2 innerPos = ImGui::GetCursorScreenPos();
			ImVec2 innerSize = ImGui::GetContentRegionAvail();
			ec->SetSceneViewRect(innerPos.x,innerPos.y,innerSize.x,innerSize.y);
			ImGui::End();
		} else{
			// Playモードは全画面。Scene領域を無効化
			ec->ClearSceneViewRect();
		}
	}
#endif

	// --- シーン更新処理 ---
	// 終了確認メニューを開いている間はゲームを止める
	if(!isScenePaused){
		SceneManager::GetInstance()->Update();
	}

	// --- ImGui 受付終了 ---
#ifdef USE_IMGUI
	ImGuiManager::GetInstance()->End();
#endif

	// --- カメラの更新 ---
	CameraManager::GetInstance()->Update();
}

// 既定では ESC キーですぐに終了リクエストを送り(ウィンドウを閉じたときと同じ)、シーンは止めない
bool Framework::UpdateQuitRequest(){
	if(input_->TriggerKey(DIK_ESCAPE)){
		endRequest_ = true;
	}
	return false;
}

void Framework::Finalize(){
	// --- マネージャーの終了処理 ---
	// 依存関係を考慮して順次解放
	SceneManager::GetInstance()->Finalize();

#ifdef USE_IMGUI
	ImGuiManager::GetInstance()->Finalize();
#endif

	SoundManager::GetInstance()->Finalize();
	PaintManager::GetInstance()->Finalize();
	ModelManager::GetInstance()->Finalize();
	TextureManager::GetInstance()->Finalize();
	CameraManager::GetInstance()->Finalize();
	SrvManager::GetInstance()->Finalize();

	// --- 基盤システムの終了 ---
	// unique_ptrにより各システムは自動的に解放される
}

} // namespace Engine
