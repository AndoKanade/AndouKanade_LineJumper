#include "GameScene.h"
#include "GameSceneInternal.h"
#include "CameraManager.h"
#include "SceneManager.h"
#include "Input.h"
#include "Application.h"
#include "EditorContext.h"
#include "systems/GameContext.h"

// レールエディター
#include "Editor/RailEditor.h"
// ステージ開始演出(タイトル → カメラの回り込み → スタート台で準備 → レールへ乗り込む)
#include "Title/StartSequence.h"
// 出発の演出(スタート台からステージのレールへ移るときの演出)
#include "Title/Departure/DepartureDirector.h"
// ゴールの的を壊したあと、大ジャンプでスタート台へ戻る演出
#include "Title/ReturnJump.h"
// 着地した後、クリアしたステージの通路の壁を壊して見せる演出
#include "Title/BarrierBreakCutscene.h"
// ゲームオブジェクト
#include "objects/Ground.h"
#include "objects/Player.h"
#include "objects/StartPlatform.h"
#include "objects/PlayerBulletManager.h"
#include "objects/HomingShotManager.h"
#include "objects/InkTank.h"
#include "objects/TargetManager.h"
#include "objects/GoalTarget.h"
#include "objects/Boss.h"
#include "objects/MidBoss.h"
#include "objects/EnemyManager.h"
#include "objects/InkEffectManager.h"
#include "objects/ComboCounter.h"
#include "objects/StageInfo.h"
#include "objects/FrameChoice.h"
// カメラ
#include "Camera/RailCamera.h"
#include "Camera/DebugTopCamera.h"
#include "Camera/ScreenImpact.h"
#include "Camera/CameraPose.h"
// UI
#include "UI/Reticle.h"
#include "UI/InkGauge.h"
#include "UI/StageHUD.h"
#include "UI/StageClearUI.h"
#include "UI/BossHpGauge.h"
#include "UI/StageLockedNotice.h"
#include "UI/TutorialHints.h"
#include "UI/FrameTutorialHints.h"
#include "UI/FrameCutIn.h"
#include "UI/RailSwitchPrompt.h"
#include "UI/KeyTargetMarker.h"
#include "UI/SpeedLines.h"
#include "UI/DamageInkEffect.h"
#include <algorithm>
#include <cmath>

// GameSceneのうち、プレイ中の毎フレームのゲーム処理(UpdateGameplayと、そこから順番に呼ぶ各段階の関数)と、飛び移り方の案内を出したときにゲームをゆっくりにする処理をまとめたファイル

using namespace Engine;
using namespace GameSceneInternal;

namespace{
	// 的・敵を狙えていないときに、弾が画面中央のレティクルへ向かって飛ぶよう、カメラの前方のこの距離の点を狙って撃ち出す
	// (カメラはプレイヤーの後ろ上にあるため、カメラと同じ向きで平行に撃つとレティクルより下にずれる)
	// 弾の射程(PlayerBulletManager::kRange)より手前にして、弾が落ち始める前にこの点を通るようにする
	// (手元はカメラの前方およそ 3 にあるため、手元からはおよそ 9 先の点になる)
	constexpr float kAimConvergeDistance = 12.0f;
	// 弾を向ける的・敵は、手元からカメラの前方へこの距離より先にあるものに限る(すぐ近くや後ろのものへ向けて、弾が横や後ろへ飛ばないようにする)
	// レティクルの中心を赤くするかを決めるときも、同じく手元より先にあるもの(撃って当たるもの)だけを見る
	constexpr float kMinAimAheadOfMuzzle = 1.0f;
	// 中ボスの体力をボスの体力ゲージに出すときに渡す形態(中ボスは形態が1つだけのため、ゲージの色と形態の印は1形態目のものにする)
	constexpr int kMidBossPhase = 1;
}

// プレイ中のゲーム処理
// 1フレームの流れだけを書き、それぞれの処理の中身は下の関数に分ける。前の処理が書き換えた値を後の処理が読むため、呼ぶ順番を変えないこと
void GameScene::UpdateGameplay(){
	GameplayFrame frame;
	// EditモードではゲームのシミュレーションをUnityのように止める(Playを押して初めて動く)。
	// カメラ位置や的の配置反映などの「表示」は両モードで行い、進行/入力/射撃だけをPlay限定にする。
	frame.isPlayMode = EditorContext::GetInstance()->IsPlayMode();

	// Playの開始・終了の切り替えと、確認用のやり直し
	UpdatePlayModeChange(frame.isPlayMode);
	// 開始演出(タイトル・出発ゲート)
	if(frame.isPlayMode){
		UpdateStartSequence();
	}

	// レール進行・操作・射撃・勝敗判定は、開始演出が終わってプレイ可能になってから動かす
	// 暗転中(クリア・ゲームオーバーへの切り替え中、落下リスタート中)も、入力や判定が二重に起きないよう止めておく
	// やられ演出の最中も、自機は弾けて消えているため止めておく
	// ゴールの的を壊してスタート台へ大ジャンプで戻っている最中も、自機を演出側で動かすため止めておく
	// スタート台に着地してクリア画面へ移るのを待っている間も、ステージは終わっているため止めておく
	frame.isGameplayActive = frame.isPlayMode && startSequence_->IsPlayable() && !sceneManager_->IsTransitioning() && !isDefeated_ && !returnJump_->IsRunning() && !isStageCleared_;
	// 開始演出のうち、スタート台の上を自由に動ける段階か(出発ゲートの前で準備中と、ゲートが開いてレールへ乗り込むまで)
	// 動き方(WASD・ジャンプ・台から落ちたときのリスタート)はプレイ中と同じで、敵・射撃・勝敗判定はまだ動かさない
	// 通路の壁を壊して見せている間は動かさない(演出を飛ばした SPACE で、そのフレームにジャンプしないよう、演出を進める前に決めておく)
	frame.isPlayerMovable = frame.isPlayMode && startSequence_->IsPlayerMovable() && !sceneManager_->IsTransitioning() && !barrierCutscene_->IsRunning();

	// ゲームの進む速さを決める
	frame.worldDeltaTime = UpdateWorldDeltaTime(frame.isGameplayActive);

	// 出発の演出を使うときは、ゲートが開いてから演出を始めるまでの間だけ、ゲートの先に出発台の目印を出す
	startPlatform_->SetDeparturePadVisible(startSequence_->IsBoarding() && departureDirector_->UsesDeparturePad());

	// マウスカーソルの表示/非表示切り替え
	UpdateCursorVisibility(frame.isPlayMode);

	// レールの進行・プレイ用カメラ・プレイヤーの姿勢
	UpdateRailRiding(frame);
	UpdatePlayCamera(frame);
	UpdatePlayerPose(frame);

	// 出発・大ジャンプ・壁を壊す演出と、演出が決めた画でのカメラの上書き
	UpdateCutscenes(frame.isPlayMode);
	ApplyDirectedCamera(frame.isPlayMode);

	// 雑魚敵の移動・攻撃と、プレイヤーの被弾
	UpdateEnemies(frame);
	if(frame.isGameplayActive){
		UpdatePlayerDamage();
	}

	// やられ演出を進め、終わったらゲームオーバー画面へ移る(Editモードへ戻ったときは止める)
	if(frame.isPlayMode && isDefeated_){
		UpdateDefeat();
	}

	// 体力切れの判定
	// 体力が0になったら残機を1つ減らしてやり直す(残機が尽きたら、やられ演出のあとゲームオーバー画面へ遷移する)
	// クリア判定と同じく、以降の落下リスタートなどの処理を行わないようここで抜ける
	// やり直しの暗転中はプレイ可能でなくなるため、残機が二重に減ることはない
	if(frame.isGameplayActive && player_->IsDead()){
		LoseLife();
		return;
	}

	// プレイヤーの移動と射撃
	UpdatePlayerMovement(frame);
	UpdateShooting(frame);

	// 枠・的・ゴールの的・中ボス・ボスの更新と、弾との当たり判定
	UpdateFrameChoice(frame);
	UpdateTargets(frame);
	UpdateGoalAndMidBoss(frame);
	UpdateBoss(frame);

	// 鍵の的を壊した結果と、弾が当たった結果の反映
	UpdateUnlockedRails();
	UpdateHitResults(frame);
	UpdateReticleAim();

	// 演出・画面の表示・案内
	UpdateEffects(frame);
	UpdateHud(frame);
	UpdateTutorial(frame);
	UpdateRailSwitchPrompt(frame);
}

// Playの開始・終了を見つけて切り替え、確認用のRキーを受け付ける
void GameScene::UpdatePlayModeChange(bool isPlayMode){
	// 確認用のRキー(タイトルからやり直す)を受け付けるか
	// ImGuiが無い構成(Release)では、遊ぶ人が誤って押して最初からにならないよう、係の人がやり直すプレイ会用の設定のときだけ受け付ける
#ifdef USE_IMGUI
	const bool canRestartByKey = true;
#else
	const bool canRestartByKey = gameContext_->stageProgress.isPlaySessionMode;
#endif

	if(isPlayMode && !wasPlayMode_){
		EnterPlayMode();
	} else if(!isPlayMode && wasPlayMode_){
		LeavePlayMode();
	} else if(isPlayMode && canRestartByKey && input_ && input_->TriggerKey(DIK_R)){
		RestartFromTitle();
	}
	wasPlayMode_ = isPlayMode;
}

// Playに入った瞬間、ゲームを初期状態から開始する(UnityのPlayと同じく毎回リセットして始まる)。
// これでPlayを押すとレール先頭=編集で見えていた画から始まる。
// 開始演出もタイトルから始め、Editモードへ戻ったときは止める。
// 落下リスタートでは ResetPlayState() だけを呼ぶため、タイトルや出発ゲートを挟まずにスタート台の上からすぐ再開する
void GameScene::EnterPlayMode(){
	// Editモード中は俯瞰デバッグカメラを使っているため、Playに入ったらプレイ用カメラに切り替える
	debugTopCamera_->Disable();
	// Playに入ったらカーソルを隠してウィンドウ内に閉じ込め、照準操作中にウィンドウ外をクリックしないようにする(TABで再表示できる)
	if(isCursorVisible_){
		isCursorVisible_ = false;
		::ShowCursor(FALSE);
	}
	// Rail Editorで編集していたレールと制御点を覚えておく(ResetPlayState()でレールを0番へ戻すと選択が消えるため、その前に取る)
	editRailIndex_ = railEditor_->GetActiveRailIndex();
	editPointIndex_ = railEditor_->GetSelectedPointIndex();
	// 制御点を選んでいないときは、設定がONでもいつも通り始める
	isPlayingFromPoint_ = startsFromSelectedPoint_ && editPointIndex_ >= 0;
	// Playに入り直したら、前回のPlayで通ったチェックポイントは忘れて最初から始める
	// 残機も満タンから始める(コンティニューで戻ってきたときも満タンにする)
	checkpoint_ = Checkpoint{};
	lives_ = kMaxLives;
	// ボスも体力満タンから始める(残機を減らしてやり直すときは戻さず、減らした体力を残す)
	// コンティニューで戻ってきたときは、残機が尽きたときの形態の最初から始める
	if(gameContext_->continuePoint.isRequested){
		boss_->ResetToPhase(gameContext_->continuePoint.bossPhase);
	} else{
		boss_->Reset();
	}
	// タイトルから新しく始めるときは、クリアしたステージとその結果も忘れ、操作の案内も最初から出す(コンティニューのときは残す)
	if(!gameContext_->continuePoint.isRequested){
		gameContext_->stageProgress.Reset();
		gameContext_->stageResult.ResetStageRecords();
		tutorialHints_->Reset();
		frameTutorialHints_->Reset();
		hasSwitchedBossRing_ = false;
		hasPlayedRailSwitchSlow_ = false;
		hasDestroyedFirstKeyTarget_ = false;
	}
	ResetPlayState();
	// ゲームオーバー画面でコンティニューを選んで戻ってきたときは、最後に通ったチェックポイントから始める
	if(gameContext_->continuePoint.isRequested){
		StartFromContinuePoint();
	} else{
		StartPlaySequence();
	}
}

// PlayからEditモードへ戻った瞬間に、進めていた演出・出ていた物を止めて、Play前の編集の状態に戻す
void GameScene::LeavePlayMode(){
	startSequence_->Stop();
	departureDirector_->Reset();
	returnJump_->Reset();
	barrierCutscene_->Reset();
	startPlatform_->ReleaseBarrierHold();
	// Play中に現れたゴールの的・中ボスが、Editモードで出たままにならないよう消す
	goalTarget_->Reset();
	midBoss_->Reset();
	// Play中に減らした・倒したボスも、Editモードでは体力満タンで出す
	boss_->Reset();
	// 飛んでいるサブウェポンの弾が、Editモードに戻った後に的を壊さないよう消す
	homingShotManager_->Clear();
	// 出ている枠と、付いている枠の力も消す
	frameChoice_->Reset();
	frameCutIn_->Reset();
	// Editモードに戻ったら、Play前に見ていた位置のまま俯瞰デバッグカメラに戻す
	debugTopCamera_->Enable();
	// Play前に編集していたレールと制御点を選び直し、続けて編集できるようにする
	railEditor_->SelectPoint(editRailIndex_,editPointIndex_);
}

// 確認用の一時的な処理:Play中にRキーでタイトルから最初からやり直す(選んだ制御点から始めているときは、その制御点からやり直す)
// 最初からやり直すため、通ったチェックポイントも忘れ、残機も満タンに戻す
void GameScene::RestartFromTitle(){
	checkpoint_ = Checkpoint{};
	lives_ = kMaxLives;
	boss_->Reset();
	gameContext_->stageProgress.Reset();
	gameContext_->stageResult.ResetStageRecords();
	tutorialHints_->Reset();
	frameTutorialHints_->Reset();
	hasSwitchedBossRing_ = false;
	hasPlayedRailSwitchSlow_ = false;
	hasDestroyedFirstKeyTarget_ = false;
	ResetPlayState();
	StartPlaySequence();
}

// 開始演出の更新(タイトル中のSPACE入力・カメラの回り込み・出発ゲートの前でのSPACE入力)
// ゲートの前にいるかは、前フレームで動かしたプレイヤーの座標で判定する
void GameScene::UpdateStartSequence(){
	startSequence_->Update(kDeltaTime,player_->GetPosition());

	// 出発ゲートを開け始めたら、そのゲートの先のステージに切り替える(ゲートの番号とステージの番号は同じ)
	// 出発の演出はステージのレールを使うため、演出を始めるより先に切り替える
	if(startSequence_->IsGateOpenTriggered()){
		SwitchStage(startPlatform_->GetSelectedGateIndex());
		// 台の上での基準の向きを、そのステージのレールの始点の向きに付け替える
		// 照準オフセットは見えている向きを変えずに0へ戻し、どこを向いていてもカウントダウンの間にレールの正面へ回るようにする
		const Vector3 stageStartRotation = railEditor_->GetRotationOnRail(0.0f);
		player_->SetPlatformBaseRotation(stageStartRotation);
		railCamera_->RecenterAim();
	}

	// ゲートのカウントダウンに合わせて飛び乗る演出は、ゲートを開け始めた瞬間に選んで始める
	// ゲートを映すカメラの代わりに演出のカメラで映すため、始めた瞬間に映っているカメラの画から動かし始める
	if(startSequence_->IsGateOpenTriggered() && departureDirector_->StartsWithGate(GetDepartureStyle())){
		const DepartureContext context = MakeDepartureContext();
		departureDirector_->Prepare(GetDepartureStyle(),context);
		startSequence_->BeginDeparture();
		CameraPose startCamera = {railCamera_->GetPosition(), railCamera_->GetRotation()};
		if(Camera* mainCamera = CameraManager::GetInstance()->GetCamera(kDefaultCameraName)){
			startCamera = {mainCamera->GetTranslate(), mainCamera->GetRotate()};
		}
		departureDirector_->Begin(context,startCamera);
	}
}

// 演出でゲームをゆっくりにする割合をまとめ、ゲームの中で進める時間を求める
float GameScene::UpdateWorldDeltaTime(bool isGameplayActive){
	// 最初に飛び移り方の案内を出したときだけ、レールを進む・敵・弾・的・しぶきをゆっくりにする
	// カメラ(照準)とキーの入力は通常の速さのままにして、落ち着いて案内のキーを押せるようにする
	UpdateRailSwitchSlow(isGameplayActive);
	// ボスが2形態目に変わった直後も、しばらくゆっくりにして、形態が変わったことを見せる
	float bossPhaseTimeScale = 1.0f;
	if(bossPhaseSlowTimer_ > 0.0f){
		bossPhaseSlowTimer_ -= kDeltaTime;
		bossPhaseTimeScale = kBossPhaseChangeTimeScale;
	}
	// 枠を選んでいる間も、ゆっくりにして落ち着いて選べるようにする(カメラ・照準は通常の速さのまま)
	// 枠を選んだとき・敵に力が付いたときのカットインを出している間も、ゆっくりにして見せる
	return kDeltaTime * railSwitchTimeScale_ * bossPhaseTimeScale * frameChoice_->GetWorldTimeScale() * frameCutIn_->GetWorldTimeScale();
}

// レールの進行と、通ったところの塗り・チェックポイント・枠・ボスの輪に乗ったときの処理
void GameScene::UpdateRailRiding(GameplayFrame& frame){
	// レール進行度を時間で進める
	player_->UpdateRailProgress(railEditor_.get(),frame.isGameplayActive,frame.worldDeltaTime);

	// オンレール/オフレールの状態に応じて、カメラ・プレイヤーの基準位置と基準向きを求める
	player_->UpdateBasePose(railEditor_.get());

	// レールを進んでいる間は、通った区間をインクの色で塗る
	// 開始演出中・Edit中・終点に着いた後は進まないため、レールを進んでいる間に含めない
	frame.isRidingRail = frame.isGameplayActive && player_->IsOnRail() && !player_->HasReachedGoal();
	if(frame.isRidingRail){
		railEditor_->PaintActiveRail(player_->GetRailT());
		// チェックポイントの制御点を通ったら、落ちたときにやり直す位置として覚えておく
		UpdateCheckpoint();
		// 枠を出す制御点を通ったら、目の前に枠を出す
		UpdateFrameChoiceTrigger();
	}

	// ボスの周りを回るループするレールに乗った瞬間に、照準を輪の中心にいるボスへ向ける
	// レールの向きは輪の接線のため、そのままだとボスが画面の横に外れる。乗った後はレールの向きに追従するため、ボスは画面のほぼ同じ位置に残る
	frame.isOnBossLoop = frame.isGameplayActive && boss_->IsActive() && player_->IsOnRail() && railEditor_->IsLoopRail(railEditor_->GetActiveRailIndex());
	if(frame.isOnBossLoop && !wasOnBossLoop_){
		railCamera_->TurnAimToward(player_->GetBasePosition(),player_->GetBaseRotation(),boss_->GetPosition());
	}
	wasOnBossLoop_ = frame.isOnBossLoop;
	// ボスの2形態目では、輪を回る速さを上げる(輪に乗っていない間は元の速さ)
	player_->SetRailSpeedRate(frame.isOnBossLoop?boss_->GetRailSpeedRate():1.0f);
}

// 照準とプレイ用カメラの更新
void GameScene::UpdatePlayCamera(const GameplayFrame& frame){
	// レティクルを雑魚敵の近くへ持っていったら、照準をその敵の中心へ寄せる(FPS のようなエイム補正。プレイ中だけ)
	// 寄せる相手は、前のフレームのカメラの向きでレティクルに一番近い敵にする
	Vector3 aimAssistTarget = {0.0f, 0.0f, 0.0f};
	const bool hasAimAssistTarget = frame.isGameplayActive && enemyManager_->FindAimAssistTarget(railCamera_->GetPosition(),railCamera_->GetForward(),railCamera_->GetAimAssistAngle(),railCamera_->GetAimAssistRange(),aimAssistTarget);
	railCamera_->SetAimAssistTarget(hasAimAssistTarget,aimAssistTarget);

	// カメラを基準位置の後ろ上に置き、照準の入力を反映する
	// スタート台の上を動ける間も照準(カメラの向き)を動かせるようにして、周りを見回せるようにする
	railCamera_->Update(player_->GetBasePosition(),player_->GetBaseRotation(),frame.isGameplayActive || frame.isPlayerMovable,input_,kDeltaTime,ground_->GetHeight(),startPlatform_.get());
	const Vector3& cameraPos = railCamera_->GetPosition();

	// Editモードで始まったときは、Playの最初と同じプレイ用カメラの画から俯瞰デバッグカメラを動かし始める
	// Playから戻ったときは Enable() 済みのため、Play前に見ていた画のまま編集を続けられる
	if(!frame.isPlayMode && !debugTopCamera_->IsEnabled()){
		debugTopCamera_->SetPose({cameraPos, railCamera_->GetRotation()});
		debugTopCamera_->Enable();
	}

#ifdef USE_IMGUI
	// レールの状態確認用デバッグ表示(Playモード中も含めて常に表示する)
	ShowStatusWindow();
#endif
}

// 復活の演出を進め、プレイヤーを今の位置と照準の向きに合わせる
void GameScene::UpdatePlayerPose(const GameplayFrame& frame){
	// 復活したときに透明な体が元に戻っていく演出を進める
	// 暗転で画面を覆っている間は進めず、画面が見えてから元に戻っていくようにする
	if(!sceneManager_->IsTransitioning()){
		player_->UpdateReveal(kDeltaTime);
	}

	// プレイヤーをレールの上に立たせ、照準の方向へ向ける
	// 座標は雑魚敵の検知判定・開始演出にも使う
	player_->UpdateTransform(railCamera_->GetRotation(),startSequence_->GetPlayerHopHeight(),frame.worldDeltaTime);
	const Vector3& playerPos = player_->GetPosition();

	// レールを進んでいる間は、足元から後ろへインクのしぶきを飛ばして勢いを見せる
	// 跳ねている間・並走レールへ飛び移っている間は足がレールから離れているため出さない
	if(frame.isRidingRail && player_->IsGroundedOnRail()){
		inkEffect_->EmitRailTrail(playerPos,-railEditor_->GetForwardOnRail(player_->GetRailT()));
	}
}

// 出発・スタート台へ戻る大ジャンプ・通路の壁を壊す演出と、クリア画面へ移るまでの待ち時間を進める
void GameScene::UpdateCutscenes(bool isPlayMode){
	const Vector3& cameraPos = railCamera_->GetPosition();

	// 出発の演出(スーパージャンプ・インクに潜る・発射台など)を進める
	// プレイヤーの表示とカメラを演出側で動かすため、プレイヤーの行列更新の後・カメラの上書きの前に行う
	// レールへ乗せ終えたら、歩いて乗り込んだときと同じく「GO!」と乗り込みの演出でプレイを始める
	if(isPlayMode && departureDirector_->IsRunning()){
		departureDirector_->Update(screenImpact_->IsHitStopping()?0.0f:kDeltaTime,{cameraPos, railCamera_->GetRotation()});
		Vector3 boardedPos;
		if(departureDirector_->ConsumeBoarded(boardedPos)){
			startSequence_->NotifyBoarded();
			PlayBoardedEffects(boardedPos);
		}
	}

	// ゴールの的を壊したあとの、スタート台へ戻る大ジャンプを進める
	// 出発の演出と同じく、プレイヤーの行列更新の後・カメラの上書きの前に行う
	if(isPlayMode && returnJump_->IsRunning()){
		returnJump_->Update(screenImpact_->IsHitStopping()?0.0f:kDeltaTime,{cameraPos, railCamera_->GetRotation()});
		// 打ち上がった瞬間に、プレイヤーをスタート台の上へ移し、照準を正面に戻しておく
		// プレイ用カメラが着地後の画(スタート台の上の画)へ動き始め、演出のカメラを最後にその画へ戻せる(表示は演出側で上書きする)
		if(returnJump_->ConsumeLaunched()){
			railEditor_->SwitchActiveRail(0);
			player_->Reset();
			player_->StartOnPlatform(startPlatform_->GetSpawnPosition(),railEditor_->GetRotationOnRail(0.0f));
			railCamera_->Reset();
			// 撃破演出を見せ終えてスタート台へ跳ぶときに「STAGE CLEAR!」を押しつけるように出し、ステージをクリアしたことをはっきり伝える
			stageClearUI_->Begin();
		}
		Vector3 landedPos;
		// スタート台へ着地したら、今のステージをクリアしたことにする
		// 最後のステージなら着地の演出を出してクリア画面へ移るのを待ち始め、それ以外はスタート台の上から次のステージを選べるようにする
		if(returnJump_->ConsumeLanded(landedPos)){
			RecordStageClear();
			const int stageIndex = railEditor_->GetStageIndex();
			if(stageIndex == StageInfo::kFinalStageIndex){
				StartStageClear(landedPos);
			} else{
				RestartFromReturnJump(landedPos);
				// クリアしたステージの通路の壁は、演出で壊れるまで立たせておき、カメラを向けて壊れるところを見せる
				startPlatform_->HoldBarrier(railEditor_->GetStageIndex());
				barrierCutscene_->Begin(*startPlatform_,railEditor_->GetStageIndex());
			}
		}
	}

	// 着地した後の、クリアしたステージの通路の壁を壊して見せる演出を進める(SPACE で飛ばせる)
	// 大ジャンプと同じく、プレイヤーの行列更新の後・カメラの上書きの前に行う
	if(isPlayMode && barrierCutscene_->IsRunning()){
		barrierCutscene_->Update(screenImpact_->IsHitStopping()?0.0f:kDeltaTime,input_ && input_->TriggerKey(DIK_SPACE));
		if(barrierCutscene_->ConsumeBroken()){
			PlayBarrierBreakEffects(barrierCutscene_->GetStageIndex(),barrierCutscene_->IsRunning());
			// 壁が壊れたら、クリアしたときのBGMを少しずつ小さくして消し始める
			startSequence_->BeginStageClearBgmFade();
		}
		// 演出が終わってプレイヤーが動けるようになった瞬間に、ステージ選択中のBGMを流し始める
		if(!barrierCutscene_->IsRunning()){
			startSequence_->PlayWaitingStageSelectBgm();
		}
	}

	// 着地の演出を見せ終えたら、クリア画面へ移る(Editモードへ戻ったときは止める)
	if(isPlayMode && isStageCleared_){
		// ボスを倒したときは、体が弾けて消えるまでの演出も進める
		if(boss_->IsDefeated()){
			UpdateBossDefeat();
		}
		UpdateStageClear();
	}
}

// 演出が画を決めている間は、その画でカメラを上書きし、最後に画面の揺れを足す
void GameScene::ApplyDirectedCamera(bool isPlayMode){
	const Vector3& cameraPos = railCamera_->GetPosition();
	const Vector3& playerPos = player_->GetPosition();

	// 開始演出中は、プレイ用カメラをプレイヤー中心に回転させた位置・向きでカメラを上書きする
	// (カメラの行列はシーン更新の後にまとめて更新されるため、ここで上書きしてもこのフレームの描画に反映される)
	// タイトルロゴも同じくプレイヤーの位置・向きを基準に配置する
	CameraPose departureCamera;
	CameraPose returnJumpCamera;
	CameraPose barrierCamera;
	if(isPlayMode && startSequence_->IsControllingCamera()){
		startSequence_->UpdateLogo(playerPos,railCamera_->GetRotation());

		Vector3 directedCameraPos;
		Vector3 directedCameraRot;
		startSequence_->CalculateCamera(playerPos,cameraPos,railCamera_->GetRotation(),directedCameraPos,directedCameraRot);
		if(Camera* mainCamera = CameraManager::GetInstance()->GetCamera(kDefaultCameraName)){
			mainCamera->SetTranslate(directedCameraPos);
			mainCamera->SetRotate(directedCameraRot);
		}
	} else if(isPlayMode && departureDirector_->GetCameraPose(departureCamera)){
		// 出発の演出中は、演出が決めた画にする(ゲートを映すカメラが戻りきる前に始めても、映っていた画から動かし始める)
		if(Camera* mainCamera = CameraManager::GetInstance()->GetCamera(kDefaultCameraName)){
			mainCamera->SetTranslate(departureCamera.position);
			mainCamera->SetRotate(departureCamera.rotate);
		}
	} else if(isPlayMode && returnJump_->GetCameraPose(returnJumpCamera)){
		// スタート台へ戻る大ジャンプの最中は、演出が決めた画にする(跳んでいるプレイヤーを追いかけ、最後にスタート台の上の画へ戻す)
		if(Camera* mainCamera = CameraManager::GetInstance()->GetCamera(kDefaultCameraName)){
			mainCamera->SetTranslate(returnJumpCamera.position);
			mainCamera->SetRotate(returnJumpCamera.rotate);
		}
	} else if(isPlayMode && barrierCutscene_->GetCameraPose({cameraPos, railCamera_->GetRotation()},barrierCamera)){
		// 通路の壁を壊して見せている間は、プレイ用カメラから壁を映す画へ回し、壊れたらプレイ用カメラへ戻す
		if(Camera* mainCamera = CameraManager::GetInstance()->GetCamera(kDefaultCameraName)){
			mainCamera->SetTranslate(barrierCamera.position);
			mainCamera->SetRotate(barrierCamera.rotate);
		}
	} else if(isPlayMode && startSequence_->IsGateCameraActive()){
		// 出発ゲートを開けている間は、ゲートの斜め前からの画へ寄せ、開ききったらプレイ用カメラへ戻す
		const CameraPose directedCamera = startSequence_->CalculateGateCamera({cameraPos, railCamera_->GetRotation()});
		if(Camera* mainCamera = CameraManager::GetInstance()->GetCamera(kDefaultCameraName)){
			mainCamera->SetTranslate(directedCamera.position);
			mainCamera->SetRotate(directedCamera.rotate);
		}
	}

	// 画面の揺れを、このフレームのカメラの位置に足す
	// 演出カメラで上書きした後に足すことで、どの画でも同じように揺れるようにする
	// (カメラの位置はレール追従カメラか演出カメラが毎フレーム設定し直すため、揺れが積み重なることはない)
	if(screenImpact_->IsShaking()){
		if(Camera* mainCamera = CameraManager::GetInstance()->GetCamera(kDefaultCameraName)){
			mainCamera->SetTranslate(mainCamera->GetTranslate() + screenImpact_->GetShakeOffset(railCamera_->GetRight(),kWorldUp));
		}
	}
}

// 雑魚敵の更新
// Edit中・開始演出中はゲームを静止させるため、経過時間を0にして表示更新のみ行わせる
// やられ演出の最中は、周りがスローで動き続けるように見せる
void GameScene::UpdateEnemies(GameplayFrame& frame){
	frame.enemyDeltaTime = 0.0f;
	if(frame.isGameplayActive){
		// 敵に速さの枠の力が付いているときは、敵の動き・攻撃・弾をまとめて速くする
		frame.enemyDeltaTime = frame.worldDeltaTime * frameChoice_->GetEnemyTimeRate();
	} else if(isDefeated_){
		frame.enemyDeltaTime = kDeltaTime * kDefeatTimeScale;
	}
	// 敵に枠の力が付いている間は、敵の体をその枠の色で点滅させ、選ばなかった枠の力が敵に付いたことを見せる
	Vector4 enemyPowerColor = {};
	frame.hasEnemyPower = frameChoice_->GetEnemyPowerColor(enemyPowerColor);
	enemyManager_->SetPowerColor(frame.hasEnemyPower,enemyPowerColor);
	enemyManager_->Update(player_->GetPosition(),frame.enemyDeltaTime);
}

// 敵弾とプレイヤーの当たり判定
// プレイ可能な間のみ判定する。連続被弾で一瞬に体力が尽きないよう、被弾後は一定時間無敵にする
void GameScene::UpdatePlayerDamage(){
	// 無敵時間の経過を進める
	player_->UpdateInvincible(kDeltaTime);
	// 被弾してからしばらくたったら、体力を少しずつ戻す
	player_->UpdateRegeneration(kDeltaTime);

	// 命中した弾は無敵中でもここで消滅させ、すり抜けて後から当たらないようにする
	// プレイヤーの行列はこのフレームの配置処理でUpdate()済み
	// 雑魚敵の弾はどれも同じダメージ、ボス・中ボスの弾は種類ごとのダメージを持つ
	float hitDamage = 0.0f;
	if(enemyManager_->CheckHitToPlayer(player_->GetHitSphere()) > 0){
		hitDamage = GlobalVariables::GetInstance()->GetFloatValue(kGameSceneGroup,kEnemyBulletDamageKey);
	}
	hitDamage = (std::max)(hitDamage,boss_->CheckHitToPlayer(player_->GetHitSphere()));
	hitDamage = (std::max)(hitDamage,midBoss_->CheckHitToPlayer(player_->GetHitSphere()));

	// 同時に複数当たっても体力の減少は1回分(一番大きいダメージ)だけにする
	// 敵に攻撃の枠、プレイヤーに防御の枠の力が付いているときは、その倍率を掛ける
	// 体力が減ったときは、画面を小さく揺らして被弾したことを伝える(無敵中で減らなかったときは揺らさない)
	if(hitDamage > 0.0f){
		if(player_->TakeDamage(hitDamage * frameChoice_->GetEnemyDamageRate() * frameChoice_->GetPlayerDamageTakenRate())){
			screenImpact_->TriggerIfStronger(kPlayerHitHitStopDuration,kPlayerHitShakeAmplitude,kPlayerHitShakeDuration);
		}
	}
}

// プレイヤーの自立(ジャンプ+WASD移動)
// どのレールにも乗れないまま地面の高さまで落ちたら、残機を1つ減らしてやり直す(残機が尽きたら、やられ演出のあとゲームオーバー画面へ遷移する)
// 開始演出でスタート台の上を動ける間も、同じ動き方で動かす
// 出発前にスタート台から落ちたときは、まだプレイを始めていないため残機を減らさずにやり直す
void GameScene::UpdatePlayerMovement(const GameplayFrame& frame){
	const Vector3& cameraPos = railCamera_->GetPosition();
	const Vector3& cameraForward = railCamera_->GetForward();

	if(frame.isGameplayActive || frame.isPlayerMovable){
		bool needsRestart = player_->UpdateMovement(input_,railEditor_.get(),startPlatform_.get(),cameraForward,railCamera_->GetRight(),ground_->GetHeight(),frame.worldDeltaTime);
		if(needsRestart){
			if(frame.isGameplayActive){
				LoseLife();
			} else{
				RestartAfterMiss();
			}
		}

		// 出発の演出を使うときは、ゲートの先の出発台の手前の線を越えたら演出を始める
		// (線は歩いてレールに乗れる範囲より手前にあるため、歩いて乗り込むより先に必ず越える)
		// 始めた瞬間に映っているカメラの画から、演出のカメラへ動かし始める
		if(startSequence_->IsBoarding() && departureDirector_->UsesDeparturePad() && startPlatform_->IsPastDepartureLine(player_->GetPosition())){
			startSequence_->BeginDeparture();
			CameraPose startCamera = {cameraPos, railCamera_->GetRotation()};
			if(Camera* mainCamera = CameraManager::GetInstance()->GetCamera(kDefaultCameraName)){
				startCamera = {mainCamera->GetTranslate(), mainCamera->GetRotate()};
			}
			departureDirector_->Begin(MakeDepartureContext(),startCamera);
		}

		// 出発ゲートをくぐってレールに乗り込んだ瞬間に、乗り込みの演出と「GO!」でプレイを始める
		if(startSequence_->IsBoarding() && player_->IsOnRail()){
			const Vector3 boardedPos = railEditor_->GetPositionOnRail(player_->GetRailT());
			startSequence_->NotifyBoarded();
			PlayBoardedEffects(boardedPos);
		}
	}
}

// メインの弾・サブウェポンの発射と、インクタンク・飛んでいる弾の更新
void GameScene::UpdateShooting(GameplayFrame& frame){
	UpdateMainShot(frame);
	UpdateHomingShot(frame);

	// インクタンクのインクを戻す(プレイ中にレールに足が着いている間だけ。左クリックを押している間は戻さない)
	inkTank_->Update(frame.isGameplayActive && player_->IsGroundedOnRail(),frame.isGameplayActive && input_ && input_->PushMouseButton(kShootMouseButton),frame.worldDeltaTime);

	// 弾の移動更新と生存時間チェック
	bulletManager_->Move(frame.worldDeltaTime);

	// 弾の与えるダメージに、プレイヤーの攻撃の枠と、敵の防御の枠の倍率を掛ける(的・敵・ゴールの的・ボスの判定より前に決める)
	// サブウェポンの弾にも同じ倍率を掛ける
	const float shotDamageRate = frameChoice_->GetPlayerDamageRate() * frameChoice_->GetEnemyDamageTakenRate();
	bulletManager_->SetDamageRate(shotDamageRate);
	homingShotManager_->SetDamageRate(shotDamageRate);
}

// 弾の発射処理(左クリックを押している間、決まった間隔で撃ち続ける。押した瞬間はすぐに1発目を撃つ)
// スタート台の上を動ける間も試し撃ちとして撃てるようにし、台に当たったところを塗れるようにする
// 試し撃ちの弾は的・敵には当たらないようにして、プレイが始まる前に的を壊したり敵を倒したりしないようにする
void GameScene::UpdateMainShot(GameplayFrame& frame){
	const Vector3& cameraPos = railCamera_->GetPosition();
	const Vector3& cameraForward = railCamera_->GetForward();

	fireCooldown_ = (std::max)(fireCooldown_ - kDeltaTime,0.0f);
	bool shootTriggered = (frame.isGameplayActive || frame.isPlayerMovable) && input_ && input_->PushMouseButton(kShootMouseButton) && fireCooldown_ <= kFireIntervalTolerance;
	// プレイ中はメインの弾もインクタンクのインクを使い、足りないときは撃たずにゲージを赤く点滅させる
	// スタート台の上の試し撃ちでは、インクを気にせず試せるようインクを使わない
	if(shootTriggered && frame.isGameplayActive && !inkTank_->TryConsume(inkTank_->GetMainShotCost())){
		shootTriggered = false;
		inkGauge_->NotifyShortage();
	}
	if(shootTriggered){
		// プレイヤーに速さの枠の力が付いているときは、連射の間隔を短くする
		fireCooldown_ = kFireInterval * frameChoice_->GetPlayerFireIntervalRate();

		// プレイヤーの手元から、レティクルの線(カメラの前方へ伸ばした線)の上の点へ向けて撃ち出す
		// 手元とカメラの位置がずれているため、決まった距離の点を狙うだけだと、それより手前や奥の的ではレティクルとずれる
		// そこで、的・敵をレティクルで狙えているときは、レティクルの線の上の、一番手前のものと同じ奥行きの点を狙う
		// (的・敵の中心そのものを狙うと、レティクルが少し外れているときに弾がそちらへ曲がり、レティクルの通りに飛ばなくなる)
		// ただし手元より手前(カメラとプレイヤーの間)にあるものを狙うと弾が後ろへ飛ぶため、手元より少し先にあるものだけを狙う
		Vector3 muzzlePos = player_->GetMuzzlePosition();
		float aimDistance = kAimConvergeDistance;
		const float minAimDistance = Dot(muzzlePos - cameraPos,cameraForward) + kMinAimAheadOfMuzzle;
		// 的・敵・ゴールの的・ボス・中ボスのどれかを狙えているときは、狙えているもののうち一番手前のものの奥行きを狙う
		float aimedDistance = 0.0f;
		if(FindNearestAimedDistance(cameraPos,cameraForward,minAimDistance,aimedDistance)){
			aimDistance = aimedDistance;
		}
		Vector3 aimPoint = cameraPos + cameraForward * aimDistance;
		Vector3 shootDirection = Normalize(aimPoint - muzzlePos);
		bulletManager_->Fire(muzzlePos,shootDirection,frame.isGameplayActive);

		// 手元から撃つ向きへインクを少し飛び散らせる
		inkEffect_->EmitInkSplash(muzzlePos,shootDirection,kMuzzleSplashCount);
	}

	frame.hasFiredMainShot = shootTriggered;
}

// サブウェポン(Q)の発射処理(ステージに出てプレイしている間だけ撃てる。スタート台の上では撃てない)
// インクが足りないときは撃たずにゲージを赤く点滅させ、狙える的が無いときは撃たずにインクも使わない
// 撃ったかは、操作の案内(サブウェポンの案内を消す)にも使う
void GameScene::UpdateHomingShot(GameplayFrame& frame){
	if(frame.isGameplayActive && input_ && input_->TriggerKey(DIK_Q)){
		const float homingShotCost = inkTank_->GetHomingShotCost();
		if(!inkTank_->CanAfford(homingShotCost)){
			inkGauge_->NotifyShortage();
		} else if(Camera* activeCamera = CameraManager::GetInstance()->GetActiveCamera()){
			frame.hasFiredHomingShot = homingShotManager_->Fire(player_->GetPosition(),railCamera_->GetForward(),activeCamera->GetViewProjectionMatrix(),*targetManager_,*goalTarget_,*enemyManager_,*railEditor_);
			if(frame.hasFiredHomingShot){
				inkTank_->TryConsume(homingShotCost);
			}
		}
	}
}

// 戦いの途中で出す枠の更新と、選んだ枠・敵に付いた枠の演出
void GameScene::UpdateFrameChoice(const GameplayFrame& frame){
	const Vector3& cameraPos = railCamera_->GetPosition();
	const Vector3& cameraForward = railCamera_->GetForward();

	// 弾が当たった枠を選び、選ばないまま枠のそばを通り過ぎたかを調べる(的・敵より先に判定し、枠に当たった弾は的・敵には当たらないようにする)
	// 枠の見た目はゆっくりにしない実際の時間で進め、プレイ中でないときは止めておく
	if(Camera* activeCamera = CameraManager::GetInstance()->GetActiveCamera()){
		// ステージが終わって力を消している間は、大ジャンプなどでゲームが止まっていても消える動きを進める
		frameChoice_->Update((frame.isGameplayActive || frameChoice_->IsReleasing())?kDeltaTime:0.0f,player_->GetBasePosition(),cameraPos,cameraForward,activeCamera->GetViewProjectionMatrix(),*bulletManager_);
	}
	// 枠を撃って選んだ瞬間に、枠からインクを飛び散らせ、画面を揺らして放射ブラーをかけ、選んだ手応えを見せる
	Vector3 chosenFramePos;
	// 選んだ枠の力を、画面を斜めに横切るカットインで見せる
	if(frameChoice_->ConsumeChosen(chosenFramePos)){
		frameCutIn_->PlayPlayer(frameChoice_->GetPlayerPowerKind());
		inkEffect_->EmitInkSplash(chosenFramePos,-cameraForward,kFrameChosenSplashCount);
		screenImpact_->Trigger(kFrameChosenHitStopDuration,kFrameChosenShakeAmplitude,kFrameChosenShakeDuration);
		if(Camera* activeCamera = CameraManager::GetInstance()->GetActiveCamera()){
			Application::GetInstance()->TriggerRadialBlur(CameraPoseMath::WorldToScreenUv(chosenFramePos,activeCamera->GetViewProjectionMatrix()),kFrameChosenRadialBlurWidth,kFrameChosenRadialBlurDuration);
		}
	}

	// 選ばなかった枠の力が敵に付いた瞬間に、その枠を枠の色で砕き、生きている敵それぞれに力が吸い込まれる演出を出す
	// 力を受け取る敵がいるときだけ、敵の側のカットインを出す(プレイヤーのカットインを出しているときは、それが抜け始めてから出す)
	std::array<FrameChoice::GivenFrame,FrameChoice::kMaxGivenFrameCount> givenFrames;
	const int givenFrameCount = frameChoice_->ConsumeEnemyPowered(givenFrames);
	bool hasPoweredEnemy = false;
	std::array<bool,FrameKind::Count> enemyPowerKinds = {};
	for(int i = 0; i < givenFrameCount; ++i){
		inkEffect_->EmitBarrierBreak(givenFrames[i].center,givenFrames[i].color);
		hasPoweredEnemy = enemyManager_->EmitPowerUpEffects(givenFrames[i].color) > 0 || hasPoweredEnemy;
		// 中ボスと戦っている間は、中ボスにも力が吸い込まれる演出を出す(枠の力は雑魚敵と同じく中ボスの弾・攻撃の速さ・受けるダメージに効く)
		if(midBoss_->IsActive()){
			inkEffect_->EmitPowerUp(midBoss_->GetPosition(),givenFrames[i].color);
			hasPoweredEnemy = true;
		}
		enemyPowerKinds[givenFrames[i].kind] = true;
	}
	if(hasPoweredEnemy){
		frameCutIn_->PlayEnemy(enemyPowerKinds);
	}
}

// 連鎖数・的・サブウェポンの弾の更新と、壊れた的の演出
void GameScene::UpdateTargets(const GameplayFrame& frame){
	// 連鎖が途切れるまでの時間を進める(Edit中・開始演出中は止めておく)
	comboCounter_->Update(frame.isGameplayActive?frame.worldDeltaTime:0.0f);

	// 的の照準判定と弾との当たり判定(弾の届く距離で狙えている的だけを大きくする)
	// レティクルの中心の色は、的以外の狙えているものも含めて後で決めるため、ここで返る狙えているかは使わない
	targetManager_->Update(railCamera_->GetPosition(),railCamera_->GetForward(),player_->GetMuzzlePosition(),*bulletManager_,frame.worldDeltaTime);

	// サブウェポンの弾を進め、着いた弾の的を壊す・ゴールの的と雑魚敵の体力を減らす
	// 壊れた的は弾が当たって壊れた的と同じ一覧に入るため、的の判定の後・壊れた的の演出の前に行う
	// ゴールの的を壊したときも、このフレームのクリア判定に入るよう、ゴールの的の更新より前に行う
	homingShotManager_->Update(frame.worldDeltaTime,*targetManager_,*goalTarget_,*enemyManager_);

	// 壊れた的ごとに、破片・しぶき・閃光を出して連鎖数を増やす
	// 演出の量は、その的を壊す前までの連鎖数で決める(連鎖が続いているほど派手にする)
	for(const Vector3& destroyedPos : targetManager_->GetDestroyedPositions()){
		inkEffect_->EmitTargetBreak(destroyedPos,comboCounter_->GetCombo());
		comboCounter_->AddHit();
	}
}

// ゴールの的・中ボスの更新と、倒したときのクリアの処理
void GameScene::UpdateGoalAndMidBoss(GameplayFrame& frame){
	// ゴールの的の並走と弾との当たり判定
	// プレイヤーがゴールのレールに乗っている間だけ、プレイヤーより先を並走させる(Edit中・開始演出中は出さない)
	// 中ボスのいるステージでは、ゴールの的の代わりに中ボスが先を飛ぶため、ゴールの的は出さない
	const bool isOnGoalRail = frame.isGameplayActive && player_->IsOnRail() && railEditor_->IsGoalRail(railEditor_->GetActiveRailIndex());
	const bool isMidBossStage = railEditor_->GetStageIndex() == StageInfo::kMidBossStageIndex;
	goalTarget_->Update(railEditor_.get(),player_->GetRailT(),isOnGoalRail && !isMidBossStage,railCamera_->GetPosition(),*bulletManager_,frame.isGameplayActive?frame.worldDeltaTime:0.0f);

	// 中ボスの更新と弾との当たり判定(ステージ3でだけ出す。Edit中・開始演出中は弾を当てず、攻撃もしない)
	// 雑魚敵と同じく、敵に付いた速さの枠の力・やられ演出のスローが効く時間で動かす
	midBoss_->Update(isMidBossStage,railEditor_.get(),player_->GetRailT(),isOnGoalRail,player_->GetPosition(),*bulletManager_,frame.isGameplayActive,frame.enemyDeltaTime);

	// ゴールの的・中ボスが現れた瞬間に「撃ちまくれ!!!」を出し、体力の多い相手を撃ち続ければよいと伝える
	const bool isGoalAppeared = goalTarget_->IsAppeared() || midBoss_->IsAppeared();
	if(isGoalAppeared && !wasGoalTargetAppeared_){
		goalBannerUI_->Begin();
	}
	wasGoalTargetAppeared_ = isGoalAppeared;

	// クリア判定
	// ゴールの的の体力を0にして壊したら(中ボスのいるステージでは、中ボスを倒したら)ステージクリアとし、撃破演出を見せてから大ジャンプでスタート台へ戻る
	// スタート台へ戻る大ジャンプの最中はプレイ可能でなくなるため、クリアの処理が二重に起きることはない
	frame.hasBrokenGoal = frame.isGameplayActive && (goalTarget_->IsDestroyed() || midBoss_->IsDefeated());
	if(frame.hasBrokenGoal){
		// 普通の的より大きな破片・多くのしぶき・大きな閃光を出し、連鎖数を増やす
		const Vector3 goalBreakPosition = midBoss_->IsDefeated()?midBoss_->GetPosition():goalTarget_->GetPosition();
		inkEffect_->EmitGoalBreak(goalBreakPosition);
		comboCounter_->AddHit();
		// 一瞬動きを止めて画面を大きく揺らし、的を中心に放射ブラーをかけて、倒した手応えを見せる
		screenImpact_->Trigger(kGoalBreakHitStopDuration,kGoalBreakShakeAmplitude,kGoalBreakShakeDuration);
		if(Camera* activeCamera = CameraManager::GetInstance()->GetActiveCamera()){
			Application::GetInstance()->TriggerRadialBlur(CameraPoseMath::WorldToScreenUv(goalBreakPosition,activeCamera->GetViewProjectionMatrix()),kGoalBreakRadialBlurWidth,kGoalBreakRadialBlurDuration);
		}
		// 壊れた的の破片を少し見せてから、大ジャンプでスタート台へ戻る
		// 飛んでいるサブウェポンの弾は、ステージが終わったため消す
		homingShotManager_->Clear();
		// 付いている枠の力も、ステージが終わったため消す(画面のまわりの枠・札は、はじけるように消える)
		frameChoice_->Release();
		// プレイ中のBGMを止めてクリアしたときのBGMに切り替え、スタート台へ戻って通路の壁が壊れるまで流す
		startSequence_->PlayStageClearBgm();
		returnJump_->Begin(MakeDepartureContext());
	}
}

// 最後のステージのボスの更新と、形態が変わったとき・倒したときの処理
void GameScene::UpdateBoss(GameplayFrame& frame){
	// ボスの更新と弾との当たり判定(最後のステージでだけ出す。Edit中・開始演出中は弾を当てず、揺れも止める)
	// プレイヤーが輪に乗っている間だけ攻撃させる。やられ演出の最中は、雑魚敵と同じくボスの弾もスローで動かす
	boss_->Update(railEditor_->GetStageIndex() == StageInfo::kFinalStageIndex,player_->GetPosition(),*bulletManager_,frame.isGameplayActive,frame.isOnBossLoop,frame.isOnBossLoop?railEditor_->GetActiveRailIndex():-1,frame.enemyDeltaTime);

	// ボスが2形態目に変わり始めたら、変わったことを見せる演出を出す
	if(boss_->ConsumePhaseChanged()){
		StartBossPhaseChange();
	}
	// ボスの輪を塗り返す攻撃を、輪の色・被弾・飛び移り方の案内に反映する
	UpdateBossRingAttack(frame.isOnBossLoop,frame.enemyDeltaTime);

	// ボスの体力を0にして倒したら、倒した演出を見せてからクリア画面へ移る
	// クリア画面へ移るのを待っている間はプレイ可能でなくなるため、倒した処理が二重に起きることはない
	frame.hasDefeatedBoss = frame.isGameplayActive && boss_->IsDefeated();
	if(frame.hasDefeatedBoss){
		StartBossDefeat();
	}
}

// 鍵の的を壊して出たレールの反映と、レールが出たことを見せる演出
void GameScene::UpdateUnlockedRails(){
	// 鍵の的を壊したら、そのレールを出す(始点から終点へ管を伸ばす)
	ApplyRailLocks(false);
	// 鍵の的を壊してレールが出たときは、壊れた的から管が伸び始める位置へ光の粒の筋を飛ばし、どのレールが出たかを目で追えるようにする
	// 出たばかりのレールの管は、このフレームで伸ばした分しか伸びていないため、伸びている先端をレールの始点として使う
	// 同じレールの鍵の的がまだ残っていてレールが出ないときは、先端が無いため飛ばさない
	for(const TargetManager::UnlockedRail& unlockedRail : targetManager_->GetUnlockedRails()){
		Vector3 railStartPosition;
		if(railEditor_->GetGrowingTubeTip(unlockedRail.railIndex,railStartPosition)){
			inkEffect_->EmitRailUnlockStreak(unlockedRail.targetPosition,railStartPosition);
		}
	}
	// 管を伸ばしている間は、伸びている先端からレールと同じ色のインクを飛び散らせ、どこにレールが出たかを目で追えるようにする
	const Vector4 railGrowColor = RailEditor::GetUnpaintedRailColor();
	for(int railIndex = 0; railIndex < railEditor_->GetRailCount(); ++railIndex){
		Vector3 tipPosition;
		if(railEditor_->GetGrowingTubeTip(railIndex,tipPosition)){
			inkEffect_->EmitRailGrowSplash(tipPosition,railGrowColor);
		}
	}
}

// 雑魚敵への被弾判定と、弾が当たったことを伝える演出
void GameScene::UpdateHitResults(const GameplayFrame& frame){
	// 雑魚敵への被弾判定
	enemyManager_->CheckHitByBullets(*bulletManager_);
	// 雑魚敵を倒したら(サブウェポンで倒したときも)、ごく短く演出の時間を止めて画面を小さく揺らし、倒した手応えを見せる
	const bool hasDefeatedEnemy = enemyManager_->ConsumeDefeated();
	if(hasDefeatedEnemy){
		screenImpact_->TriggerIfStronger(kEnemyDefeatHitStopDuration,kEnemyDefeatShakeAmplitude,kEnemyDefeatShakeDuration);
	}

	// このフレームで弾(サブウェポンの弾も)が何かに当たったら、レティクルにヒットマーカーを出す
	// 的を壊した・雑魚敵を倒した・ゴールの的を壊した・中ボスやボスを倒したときは、倒したときのマーカーにする
	// 当たったかは、両方の記録をこのフレームで読んで消すため、両方とも先に読む
	const bool hasBulletHit = bulletManager_->ConsumeHit();
	const bool hasHomingHit = homingShotManager_->ConsumeHit();
	if(hasBulletHit || hasHomingHit){
		const bool isKill = !targetManager_->GetDestroyedPositions().empty() || hasDefeatedEnemy || frame.hasBrokenGoal || frame.hasDefeatedBoss;
		reticle_->NotifyHit(isKill);
	}

	// 飛んでいる弾の描画用の行列を更新する(命中・生存時間切れの弾は未使用に戻り、次の発射で使い回す)
	bulletManager_->UpdateTransforms();
}

// 狙えているもののうち一番手前のもの(撃った弾が最初に当たるもの)が、弾の届く距離にあるときだけレティクルの中心を赤くする
// 遠くのものにレティクルを合わせただけで赤くすると、撃てば当たると勘違いさせるため、
// 弾を撃つときと同じ求め方で撃つ点を決め、手元からその点までが弾の射程(まっすぐ飛ぶ距離)以内かを見る
void GameScene::UpdateReticleAim(){
	const Vector3& cameraPos = railCamera_->GetPosition();
	const Vector3& cameraForward = railCamera_->GetForward();

	const Vector3 reticleMuzzlePos = player_->GetMuzzlePosition();
	const float reticleMinDistance = Dot(reticleMuzzlePos - cameraPos,cameraForward) + kMinAimAheadOfMuzzle;
	float reticleAimDistance = 0.0f;
	bool isAimingInRange = false;
	if(FindNearestAimedDistance(cameraPos,cameraForward,reticleMinDistance,reticleAimDistance)){
		const Vector3 reticleAimPoint = cameraPos + cameraForward * reticleAimDistance;
		isAimingInRange = Length(reticleAimPoint - reticleMuzzlePos) <= bulletManager_->GetRange();
	}
	reticle_->SetAiming(isAimingInRange);
}

// インクの演出・スピード線・体力の表現・インクのゲージの更新
void GameScene::UpdateEffects(const GameplayFrame& frame){
	// 演出の更新(このフレームで出した分も含めて行列を求めるため、出す処理がすべて終わってから行う)
	// ヒットストップ中は、飛び散ったインクも空中で止める
	// やられ演出の最中は、弾けたインクがゆっくり飛び散っていくように見せる
	// ゴールの的を壊してから跳ぶまでの間も、壊れた的の破片がゆっくり飛び散っていくように見せる
	float inkTimeScale = 1.0f;
	if(isDefeated_){
		inkTimeScale = kDefeatTimeScale;
	} else if(returnJump_->IsWaiting() || boss_->IsDefeated()){
		// ボスを倒してクリア画面へ移るまでの間も、同じようにゆっくり飛び散らせる
		inkTimeScale = kGoalBreakTimeScale;
	}
	const float effectUpdateDeltaTime = screenImpact_->IsHitStopping()?0.0f:frame.worldDeltaTime * inkTimeScale;
	inkEffect_->Update(effectUpdateDeltaTime);

	// スピード線はレールを進んでいる間だけ出す
	speedLines_->Update(frame.isRidingRail,kDeltaTime);

	// 体力の表現の更新(Play中だけ出し、Editモードでは外す)
	damageInkEffect_->Update(player_->GetHpRate(),frame.isPlayMode,kDeltaTime);

	// インクの残りのゲージの更新
	inkGauge_->Update(inkTank_->GetRate(),kDeltaTime);
}

// 残機・体力ゲージなどの画面の表示と、鍵の的の目印の更新
void GameScene::UpdateHud(GameplayFrame& frame){
	// 画面表示の更新(左上のアイコンには残機を出す)
	// 残機を失ったときのアイコンが割れる動きは、やり直しの暗転が明けて画面が見えるようになってから始める
	stageHUD_->Update(lives_,kMaxLives,targetManager_->GetDestroyedCount(),targetManager_->GetTotalCount(),*comboCounter_,!sceneManager_->IsTransitioning(),kDeltaTime);
	// ボスの体力ゲージは、プレイが始まっていて、ボスがまだ倒されていない間だけ出す
	// 中ボスと戦っている間は、同じゲージに中ボスの体力を出す(形態は1つだけ)
	if(midBoss_->IsActive()){
		bossHpGauge_->Update(frame.isPlayMode && startSequence_->IsPlayable(),midBoss_->GetHp(),midBoss_->GetMaxHp(),kMidBossPhase,kDeltaTime);
	} else{
		bossHpGauge_->Update(frame.isPlayMode && startSequence_->IsPlayable() && boss_->IsActive(),boss_->GetHp(),boss_->GetMaxHp(),boss_->GetPhase(),kDeltaTime);
	}
	// 「STAGE CLEAR!」の表示の動きを進める(出していないときは何もしない)
	stageClearUI_->Update(kDeltaTime);
	goalBannerUI_->Update(kDeltaTime);
	// カットインはゆっくりにしていない、実際の時間で進める
	frameCutIn_->Update(kDeltaTime);
	bossPhaseBannerUI_->Update(kDeltaTime);
	bossRingHintUI_->Update(kDeltaTime);
	// プレイ会用の設定で閉じているゲートの前に、台の上を歩いて来たら「いまは遊べないよ!!」を出す
	stageLockedNotice_->Update(frame.isPlayerMovable && startPlatform_->IsInFrontOfPlaySessionClosedGate(player_->GetPosition()),kDeltaTime);
	// レールを進んでいる間に、生きている鍵の的が近くにあるかを調べる(鍵の的の目印と案内に使う)
	Vector3 nearestKeyTargetPos{};
	frame.isKeyTargetNear = frame.isGameplayActive && player_->IsOnRail() && targetManager_->FindNearestKeyTarget(player_->GetPosition(),kKeyTargetGuideDistance,nearestKeyTargetPos);
	if(targetManager_->HasDestroyedKeyTarget()){
		hasDestroyedFirstKeyTarget_ = true;
	}
	// 最初の鍵の的を壊すまでは、近くの鍵の的の上に「▼」を出して気づいてもらう
	if(Camera* activeCamera = CameraManager::GetInstance()->GetActiveCamera()){
		keyTargetMarker_->Update(frame.isKeyTargetNear && !hasDestroyedFirstKeyTarget_,nearestKeyTargetPos,railCamera_->GetPosition(),railCamera_->GetForward(),activeCamera->GetViewProjectionMatrix(),kDeltaTime);
	}
}

// 枠の遊び方の案内と、操作の案内の更新
void GameScene::UpdateTutorial(const GameplayFrame& frame){
	// 枠の遊び方の案内を、枠を立てている・力が付いている場面に合わせて出す
	// 操作の案内と同じ場所に出すため、操作の案内より先に決め、出している間は操作の案内を待たせる
	FrameTutorialHints::Situation frameTutorialSituation;
	frameTutorialSituation.isRiding = frame.isGameplayActive && player_->IsOnRail();
	frameTutorialSituation.isChoosing = frameChoice_->IsChoosing();
	frameTutorialSituation.choosingFrameCount = frameChoice_->GetChoosingFrameCount();
	frameTutorialSituation.hasPlayerPower = frameChoice_->HasPlayerPower();
	frameTutorialSituation.hasEnemyPower = frame.hasEnemyPower;
	frameTutorialHints_->Update(frameTutorialSituation,kDeltaTime);

	// 操作の案内を、台の上・レールの上での操作に合わせて進める
	TutorialHints::Situation tutorialSituation;
	tutorialSituation.isOnPlatform = frame.isPlayerMovable;
	tutorialSituation.isRiding = frame.isGameplayActive && player_->IsOnRail();
	tutorialSituation.playerPosition = player_->GetPosition();
	tutorialSituation.hasFired = frame.hasFiredMainShot;
	tutorialSituation.hasOpenedGate = startSequence_->IsGateOpenTriggered();
	tutorialSituation.hasDestroyedTarget = !targetManager_->GetDestroyedPositions().empty();
	tutorialSituation.isKeyTargetNear = frame.isKeyTargetNear;
	tutorialSituation.hasDestroyedKeyTarget = targetManager_->HasDestroyedKeyTarget();
	tutorialSituation.hasFiredHomingShot = frame.hasFiredHomingShot;
	// 飛び移り方の案内は、この後で求めるため前のフレームに出した側で調べる
	tutorialSituation.isRailSwitchPromptShown = lastRailSwitchSide_ != 0;
	tutorialSituation.isFrameHintShown = frameTutorialHints_->IsShowing();
	tutorialHints_->Update(tutorialSituation,kDeltaTime);
}

// 鍵の的を壊して出た、まだ乗っていないレールへ飛び移れるときは、そのレールがある側に押すキーを出す
// 乗っているレールは乗ったことにし、一度乗った鍵のレールには案内を出さない(戻る向きに出さないようにする)
// 跳ねている途中も空中から飛び移れるため、跳ねている間も案内を出したままにする
void GameScene::UpdateRailSwitchPrompt(const GameplayFrame& frame){
	const int activeRailIndex = railEditor_->GetActiveRailIndex();
	if(frame.isGameplayActive && player_->IsOnRail() && activeRailIndex >= 0 && activeRailIndex < static_cast<int>(riddenRails_.size())){
		riddenRails_[activeRailIndex] = true;
	}
	int railSwitchSide = 0;
	if(frame.isGameplayActive && player_->CanSwitchRail()){
		int sideRailIndex = -1;
		const int side = player_->FindSideRailDirection(railEditor_.get(),railCamera_->GetRight(),sideRailIndex);
		const bool isRidden = sideRailIndex >= 0 && sideRailIndex < static_cast<int>(riddenRails_.size()) && riddenRails_[sideRailIndex];
		if(side != 0 && targetManager_->IsKeyRail(sideRailIndex) && !isRidden){
			railSwitchSide = side;
		}
	}
	railSwitchPrompt_->Update(railSwitchSide,kDeltaTime);
	lastRailSwitchSide_ = railSwitchSide;
}

// レティクルの線の上で狙えている的・敵・ゴールの的・ボス・中ボスのうち、一番手前のものの奥行きを求める
// 撃った弾は線の上の一番手前のものに当たるため、狙えているもののうち、カメラの前方に沿った距離が一番短いものを選ぶ
bool GameScene::FindNearestAimedDistance(const Vector3& cameraPos,const Vector3& cameraForward,float minDistance,float& outDistance) const{
	bool isAimingAny = false;

	Vector3 aimedTargetPos;
	float aimedTargetDistance = 0.0f;
	if(targetManager_->FindAimedTarget(cameraPos,cameraForward,minDistance,aimedTargetPos,aimedTargetDistance)){
		outDistance = aimedTargetDistance;
		isAimingAny = true;
	}
	Vector3 aimedEnemyPos;
	float aimedEnemyDistance = 0.0f;
	if(enemyManager_->FindAimedEnemy(cameraPos,cameraForward,minDistance,aimedEnemyPos,aimedEnemyDistance) && (!isAimingAny || aimedEnemyDistance < outDistance)){
		outDistance = aimedEnemyDistance;
		isAimingAny = true;
	}
	// ゴールの的は左右・上下に揺れながら並走するため、狙えているときは同じように奥行きを合わせて当てやすくする
	float aimedGoalDistance = 0.0f;
	if(goalTarget_->FindAimed(cameraPos,cameraForward,minDistance,aimedGoalDistance) && (!isAimingAny || aimedGoalDistance < outDistance)){
		outDistance = aimedGoalDistance;
		isAimingAny = true;
	}
	// ボスを狙えているときは、レティクルの線が体に入る手前の面の奥行きにする
	float aimedBossDistance = 0.0f;
	if(boss_->FindAimed(cameraPos,cameraForward,minDistance,aimedBossDistance) && (!isAimingAny || aimedBossDistance < outDistance)){
		outDistance = aimedBossDistance;
		isAimingAny = true;
	}
	// 中ボスもボスと同じく、レティクルの線が体に入る手前の面の奥行きにする
	float aimedMidBossDistance = 0.0f;
	if(midBoss_->FindAimed(cameraPos,cameraForward,minDistance,aimedMidBossDistance) && (!isAimingAny || aimedMidBossDistance < outDistance)){
		outDistance = aimedMidBossDistance;
		isAimingAny = true;
	}
	return isAimingAny;
}

// 最初に飛び移り方の案内を出したときだけ、ゲームをゆっくりにする
// 速さは目標の速さへ指数的に近づけ、急に止まったように見えないようにする(実際の時間で変える)
void GameScene::UpdateRailSwitchSlow(bool isGameplayActive){
	if(!isGameplayActive){
		isRailSwitchSlowActive_ = false;
	} else if(!hasPlayedRailSwitchSlow_ && lastRailSwitchSide_ != 0){
		hasPlayedRailSwitchSlow_ = true;
		isRailSwitchSlowActive_ = true;
		railSwitchSlowTimer_ = 0.0f;
	} else if(isRailSwitchSlowActive_){
		railSwitchSlowTimer_ += kDeltaTime;
		// 飛び移った(案内が消えた)か、飛び移れなくなったか、最大の時間がたったら戻す
		if(lastRailSwitchSide_ == 0 || railSwitchSlowTimer_ >= kRailSwitchSlowMaxDuration){
			isRailSwitchSlowActive_ = false;
		}
	}

	const float targetScale = isRailSwitchSlowActive_?kRailSwitchSlowTimeScale:1.0f;
	const float changeRate = 1.0f - std::exp(-kRailSwitchSlowSharpness * kDeltaTime);
	railSwitchTimeScale_ += (targetScale - railSwitchTimeScale_) * changeRate;
}
