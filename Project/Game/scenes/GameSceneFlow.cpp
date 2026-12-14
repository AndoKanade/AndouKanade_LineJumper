#include "GameScene.h"
#include "GameSceneInternal.h"
#include "CameraManager.h"
#include "SceneManager.h"
#include "Application.h"
#include "GlobalVariables.h"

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
#include "objects/ContinuePoint.h"
#include "objects/StageResult.h"
#include "objects/StageInfo.h"
#include "objects/FrameChoice.h"
// カメラ
#include "Camera/RailCamera.h"
#include "Camera/ScreenImpact.h"
#include "Camera/CameraPose.h"
// UI
#include "UI/StageClearUI.h"
#include "UI/FrameCutIn.h"
#include "UI/InkGauge.h"
#include "UI/BossHpGauge.h"
#include "UI/StageLockedNotice.h"
#include "UI/RailSwitchPrompt.h"
#include "UI/KeyTargetMarker.h"
#include "UI/SpeedLines.h"
#include <algorithm>
#include <cmath>
#include <vector>

// GameSceneのうち、ゲームの流れ(始め直し・レールへの乗り込み・チェックポイント・ミスと残機・ステージの切り替えと鍵のレール・出発と帰還・クリア・壁を壊す演出)をまとめたファイル

using namespace GameSceneInternal;

namespace{
	// 鍵の的を壊して出たレールの管を伸ばす速さを、レールを進む全体の速さより速くする量(1秒あたりの長さ)
	constexpr float kRailUnlockExtraSpeed = 3.0f;
}

// ゲームを初期状態(レール先頭)から始め直す
// Playに入った瞬間と、レールから落ちたときのリスタートで共通して使う
void GameScene::ResetPlayState(){
	// やり直してループするレールに乗り直したときも、照準をボスへ向け直す
	// 輪に乗っている間はゲートからのレールを出ていない状態にしているため、下でレールの出方を求めるより先に忘れておく
	wasOnBossLoop_ = false;
	lastBossLoopRailIndex_ = -1;
	// レール位置・オンレール状態・体力を初期状態に戻す
	player_->Reset();
	player_->SetRailSpeedRate(1.0f);
	// 照準を正面に戻す
	railCamera_->Reset();
	// 的を復活させる
	targetManager_->Reset();
	// ゴールの的も、体力満タンでゴールのレールに乗るまで出ていない状態に戻す
	goalTarget_->Reset();
	// 中ボスも、体力満タンでゴールのレールに乗るまで出ていない状態に戻し、撃った弾も消す
	midBoss_->Reset();
	// 開始時に残っている弾もリセットし、次に押したときすぐ撃てるようにする
	bulletManager_->Clear();
	fireCooldown_ = 0.0f;
	// 飛んでいるサブウェポンの弾も消し、生き返らせた的をやり直した直後に壊さないようにする
	homingShotManager_->Clear();
	// インクタンクは満タンに戻し、ゲージの点滅も止める
	inkTank_->Reset();
	inkGauge_->Reset();
	// 出ている枠と、プレイヤー・敵に付いている枠の力も消し、枠を出す制御点もまだ通っていないことにする
	frameChoice_->Reset();
	isFrameChoicePointKnown_ = false;

	// レールを0番へ戻し、インクで塗った区間も消す
	if(railEditor_){
		railEditor_->SwitchActiveRail(0);
		railEditor_->ClearPaint();
		railEditor_->ClearRailTints();

		// プレイヤーを台の真ん中から始めさせる(今のステージのレールの向き、つまりそのステージのゲートの方を向かせる)
		player_->StartOnPlatform(startPlatform_->GetSpawnPosition(),railEditor_->GetRotationOnRail(0.0f));

		// 的をすべて復活させたため、鍵の的があるレールは出ていない状態にすぐ戻す
		ApplyRailLocks(true);
		ResetOtherStageRailLocks();
		// 始め直したら、どのレールにもまだ乗っていないことにする
		riddenRails_.assign(static_cast<size_t>(railEditor_->GetRailCount()),false);
		resultPassedRailTs_.assign(static_cast<size_t>(railEditor_->GetRailCount()),kNotRiddenRailT);
	}

	// 出ている演出・連鎖数・スピード線・画面の揺れ・出発の演出も消す
	inkEffect_->Reset();
	screenImpact_->Reset();
	departureDirector_->Reset();
	returnJump_->Reset();
	// 壁を壊す演出の途中でやり直したときは、演出を止め、クリアしたステージの壁は壊れた状態にする
	barrierCutscene_->Reset();
	startPlatform_->ReleaseBarrierHold();
	comboCounter_->Reset();
	speedLines_->Reset();
	stageClearUI_->Reset();
	goalBannerUI_->Reset();
	frameCutIn_->Reset();
	wasGoalTargetAppeared_ = false;
	bossPhaseBannerUI_->Reset();
	bossRingHintUI_->Reset();
	bossPhaseSlowTimer_ = 0.0f;
	wasBossRingAttacking_ = false;
	stageLockedNotice_->Reset();
	railSwitchPrompt_->Reset();
	keyTargetMarker_->Reset();

	// 雑魚敵も撃破前の初期状態(体力満タン)から始める
	enemyManager_->Reset();
	// ボスは減らした体力を残したまま、撃った弾だけを消して攻撃を最初からやり直させる
	boss_->ResetAttack();

	// やられ演出の最中にRキーなどでやり直したときも、自機を出して操作できる状態に戻す
	isDefeated_ = false;
	defeatTimer_ = 0.0f;
	isStageCleared_ = false;
	stageClearTimer_ = 0.0f;

	// やり直したら、ゆっくりにしている途中でも元の速さに戻す(最初の1回を済ませたかは残す)
	isRailSwitchSlowActive_ = false;
	railSwitchSlowTimer_ = 0.0f;
	railSwitchTimeScale_ = 1.0f;
	lastRailSwitchSide_ = 0;
}

// Editモードで、前回のPlayで変わったものをPlayする前の状態に戻す
// Editモードの選択パネルの「Reset Play」ボタンから呼ぶ
void GameScene::ResetForEdit(){
	// ResetPlayState()はレールを0番へ切り替えて選択を消すため、編集中のレールと制御点を先に覚えておく
	const int railIndex = railEditor_->GetActiveRailIndex();
	const int pointIndex = railEditor_->GetSelectedPointIndex();

	// クリアしたステージを忘れ、通路の壁・ゲートのランプを元に戻す
	// 台のインクを消すときに、クリアしたゲートの前の床を塗り直さないよう、インクを消すより先に忘れる
	StageInfo::ResetProgress();

	// 的・敵・レールの塗りと出方・プレイヤーの位置などを初期状態に戻す
	ResetPlayState();

	// 開けたゲートを閉じ、台に塗ったインクも消す
	startPlatform_->ResetGate();
	startPlatform_->ClearInk();

	// 編集していたレールと制御点を選び直し、続けて編集できるようにする
	railEditor_->SelectPoint(railIndex,pointIndex);
}

// タイトル・スタート演出を始め、デバッグ用の設定に合わせてレールへ乗せる
void GameScene::StartPlaySequence(){
	// 選んだ制御点から始めるときも、タイトル・スタート台を飛ばしてすぐプレイを始める
	startSequence_->Start(skipTitle_ || isPlayingFromPoint_);
	if(isPlayingFromPoint_){
		BoardAtPlayStartPoint();
	} else if(skipTitle_){
		// タイトルを飛ばすときはスタート台の上も飛ばし、レールの始点に乗せた状態からすぐ始める
		player_->BoardRailStart();
	}
}

// ゲームオーバー画面でコンティニューを選んだときに、タイトル・スタート台を飛ばして最後に通ったチェックポイントから始める
// ResetPlayState()でレールを0番へ戻し、的もすべて復活させているため、その後に呼ぶ
void GameScene::StartFromContinuePoint(){
	// 1回使ったら下ろし、タイトルからやり直したときなどに同じ位置から始めないようにする
	ContinuePoint::isRequested = false;
	startSequence_->Start(true);

	// 再開した後にまたレールから落ちたときも、同じチェックポイントからやり直せるよう覚え直す
	checkpoint_.railIndex = ContinuePoint::railIndex;
	checkpoint_.pointIndex = ContinuePoint::pointIndex;
	checkpoint_.targetAliveStates = ContinuePoint::targetAliveStates;
	checkpoint_.resultPassedRailTs = ContinuePoint::resultPassedRailTs;
	if(checkpoint_.railIndex >= 0){
		RespawnAtCheckpoint();
	} else{
		// チェックポイントを通る前に残機が尽きたときは、レールの始点から始める
		player_->BoardRailStart();
	}
	// 落ちたときのやり直しと同じく、透明な体がだんだん元に戻る見せ方で始める
	player_->StartReveal(GetRespawnRevealStyle(),kRespawnRevealDuration);
}

// Playに入ったときに覚えておいた制御点の位置からレールに乗せる
// ResetPlayState()でレールを0番へ戻しているため、制御点のあるレールへ切り替えてから乗せる
void GameScene::BoardAtPlayStartPoint(){
	railEditor_->SwitchActiveRail(editRailIndex_);
	player_->BoardRailStart(railEditor_->GetTOfControlPoint(editPointIndex_));
}

// レールを進んでいる間に、チェックポイントの制御点を通ったら、その位置と壊した的を覚えておく
// 同じチェックポイントを通り直したとき(チェックポイントからやり直した直後など)は覚え直さない
void GameScene::UpdateCheckpoint(){
	const int pointIndex = railEditor_->FindPassedCheckpoint(player_->GetRailT());
	if(pointIndex < 0){
		return;
	}
	const int railIndex = railEditor_->GetActiveRailIndex();
	if(railIndex == checkpoint_.railIndex && pointIndex == checkpoint_.pointIndex){
		return;
	}
	// 選んだ制御点から始めているときは、始めた位置より手前のチェックポイントは通ったものとしない(落ちても選んだ制御点から始め直せるようにする)
	if(isPlayingFromPoint_ && railIndex == editRailIndex_ && pointIndex <= editPointIndex_){
		return;
	}
	checkpoint_.railIndex = railIndex;
	checkpoint_.pointIndex = pointIndex;
	checkpoint_.targetAliveStates = targetManager_->GetAliveStates();
	checkpoint_.resultPassedRailTs = resultPassedRailTs_;
}

// 枠を出す制御点を通ったら、その制御点に設定した左右の枠を出す
// 進行度は少しずつしか進まないため、通った制御点が前のフレームと変わったときだけ出す
// レールに乗った直後(やり直し・飛び移り・ループするレールの乗り始め)は、乗った位置より手前の制御点を通ったものとして覚えるだけにし、枠は出さない
void GameScene::UpdateFrameChoiceTrigger(){
	const int railIndex = railEditor_->GetActiveRailIndex();
	const int pointIndex = railEditor_->FindPassedFrameChoicePoint(player_->GetRailT());
	if(!isFrameChoicePointKnown_ || railIndex != lastFrameChoiceRailIndex_){
		lastFrameChoiceRailIndex_ = railIndex;
		lastFrameChoicePointIndex_ = pointIndex;
		isFrameChoicePointKnown_ = true;
		return;
	}
	// ループするレールでは、1周して進行度が始点側へ戻ると手前の制御点に変わるため、周回ごとにもう一度出す
	if(pointIndex < 0 || pointIndex == lastFrameChoicePointIndex_){
		return;
	}
	lastFrameChoicePointIndex_ = pointIndex;

	// 枠はプレイヤーからレールに沿って先の位置に立てる
	// 進行度を距離へ直す計算は今の位置の傾きで近似するため、曲がっているレールでも先の位置がずれないよう、短い距離ずつ進める
	const float placeDistance = frameChoice_->GetPlaceDistance();
	const int stepCount = (std::max)(static_cast<int>(std::ceil(placeDistance / kFrameAnchorStepDistance)),1);
	const float stepDistance = placeDistance / static_cast<float>(stepCount);
	const bool isLoopRail = railEditor_->IsLoopRail(railIndex);
	float anchorT = player_->GetRailT();
	for(int i = 0; i < stepCount; ++i){
		anchorT = railEditor_->AdvanceTByDistance(anchorT,stepDistance);
		// ループするレールは1周したら始点側へ回し、ループしないレールは終点で止める
		anchorT = isLoopRail?anchorT - std::floor(anchorT):(std::min)(anchorT,1.0f);
	}
	const RailEditor::ControlPoint& point = railEditor_->GetControlPoint(pointIndex);
	frameChoice_->Begin(point.frameLeftKind,point.frameRightKind,railEditor_->GetPositionOnRail(anchorT),railEditor_->GetForwardOnRail(anchorT));
}

// 最後に通ったチェックポイントの位置からレールに乗せ、壊した的をチェックポイントを通った時点の状態に戻す
// ResetPlayState()でレールを0番へ戻し、的もすべて復活させているため、その後に呼ぶ
void GameScene::RespawnAtCheckpoint(){
	railEditor_->SwitchActiveRail(checkpoint_.railIndex);
	player_->BoardRailStart(railEditor_->GetTOfControlPoint(checkpoint_.pointIndex));
	targetManager_->RestoreAliveStates(checkpoint_.targetAliveStates);
	// レールごとにどこまで進んだかも、チェックポイントを通った時点に戻す(やり直す前に進んだ、もう一方の道を数えないようにする)
	// レールの本数が違う記録(ステージを切り替えた後など)は使わず、始め直したときの何も乗っていない状態のままにする
	if(checkpoint_.resultPassedRailTs.size() == resultPassedRailTs_.size()){
		resultPassedRailTs_ = checkpoint_.resultPassedRailTs;
	}
	// チェックポイントを通った時点で出ていたレールは出たまま、出ていなかったレールは出ていない状態にすぐ戻す
	ApplyRailLocks(true);
}

// 暗転で画面を覆っている間に、最後に通ったチェックポイント(通っていなければスタート台)からやり直す
// 一瞬で始点へ戻ると何が起きたか分かりにくいため、覆い終わってから戻す
void GameScene::RestartAfterMiss(){
	sceneManager_->StartTransition([this](){
		ResetPlayState();
		// チェックポイントを通っていれば、そこから始め直す
		// 通っていなくても、選んだ制御点から始めているときは、落ちても同じ制御点から始め直す
		if(checkpoint_.railIndex >= 0){
			RespawnAtCheckpoint();
		} else if(isPlayingFromPoint_){
			BoardAtPlayStartPoint();
		}
		// 透明な体がだんだん元に戻る見せ方で、復活したことを分かりやすくする
		player_->StartReveal(GetRespawnRevealStyle(),kRespawnRevealDuration);
	},GetTransitionStyle(kFallTransitionKey));
}

// 落下・体力切れで残機を1つ減らし、残っていればやり直し、尽きたらやられ演出を始める
void GameScene::LoseLife(){
	--lives_;
	if(lives_ > 0){
		RestartAfterMiss();
		return;
	}

	// ゲームオーバー画面でコンティニューを選んだら最後に通ったチェックポイントから始められるよう、シーンが作り直される前に書き込んでおく
	ContinuePoint::railIndex = checkpoint_.railIndex;
	ContinuePoint::pointIndex = checkpoint_.pointIndex;
	ContinuePoint::targetAliveStates = checkpoint_.targetAliveStates;
	ContinuePoint::resultPassedRailTs = checkpoint_.resultPassedRailTs;
	// コンティニューでは、残機が尽きたときのボスの形態の最初から戦い直せるようにする
	ContinuePoint::bossPhase = boss_->GetPhase();
	// すぐに切り替えず、やられ演出で「やられた」ことを見せてからゲームオーバー画面へ移る
	StartDefeat();
}

// 残機が尽きたときのやられ演出を始める
// 自機をピンクのインクにして弾けさせ、一瞬動きを止めて画面を揺らし、自機を中心に放射ブラーをかける
void GameScene::StartDefeat(){
	isDefeated_ = true;
	defeatTimer_ = 0.0f;
	// プレイ中のBGMは、やられ演出の間に少しずつ小さくして消す
	startSequence_->BeginGameplayBgmFade();

	const Vector3 burstPosition = player_->GetHitSphere().center;
	inkEffect_->EmitDefeatBurst(burstPosition);
	screenImpact_->Trigger(kDefeatHitStopDuration,kDefeatShakeAmplitude,kDefeatShakeDuration);
	if(Camera* activeCamera = CameraManager::GetInstance()->GetActiveCamera()){
		Application::GetInstance()->TriggerRadialBlur(CameraPoseMath::WorldToScreenUv(burstPosition,activeCamera->GetViewProjectionMatrix()),kDefeatRadialBlurWidth,kDefeatRadialBlurDuration);
	}
}

// やられ演出を進め、終わったらゲームオーバー画面へ移る
// ゲームオーバーは暗いインクが上から垂れてきて画面を覆う演出で切り替える
void GameScene::UpdateDefeat(){
	const bool wasWaiting = defeatTimer_ < kDefeatDuration;
	defeatTimer_ += kDeltaTime;
	if(wasWaiting && defeatTimer_ >= kDefeatDuration){
		sceneManager_->ChangeScene("GAMEOVER",SceneTransition::Style::InkDrip);
	}
}

// 鍵の的が残っていて出ていないレールを求め、レールの描き方と着地できるレールに反映する
// レールが出ているかは的が壊れているかから毎回求めるため、チェックポイントで的を戻すとレールも一緒に戻る
void GameScene::ApplyRailLocks(bool isInstant){
	lockedRails_.assign(static_cast<size_t>(railEditor_->GetRailCount()),false);
	targetManager_->FillLockedRails(lockedRails_);

	// ボスのいるステージでは、ボスの形態とプレイヤーの位置でもレールの出方を決める
	if(railEditor_->GetStageIndex() == StageInfo::kFinalStageIndex){
		// 2形態目で現れる輪は、2形態目に変わるまで出さない(変わったら、鍵のレールと同じく管を伸ばして出す)
		const int phase2RailIndex = boss_->GetPhase2RailIndex();
		if(!boss_->IsSecondPhase() && phase2RailIndex >= 0 && phase2RailIndex < static_cast<int>(lockedRails_.size())){
			lockedRails_[phase2RailIndex] = true;
		}
		// 輪に乗っている間は、ゲートからのレール(ループしないレール)を出ていない状態にする
		// 輪のすぐ横を通っているため、出したままだと、輪から輪へ飛び移るときに一番近いレールとして選ばれて飛び移れない区間ができる
		if(wasOnBossLoop_){
			for(int i = 0; i < static_cast<int>(lockedRails_.size()); ++i){
				if(!railEditor_->IsLoopRail(i)){
					lockedRails_[i] = true;
				}
			}
		}
	}
	if(isInstant){
		railEditor_->ResetRailLocks(lockedRails_);
	} else{
		// 出たレールの管は、プレイヤーがレールを進む速さより少し速く伸ばし、追いつかれずに先へ伸びていくように見せる
		const float growSpeed = GlobalVariables::GetInstance()->GetFloatValue(kGameSceneGroup,kRailSpeedKey) + kRailUnlockExtraSpeed;
		railEditor_->UpdateRailLocks(lockedRails_,growSpeed,kDeltaTime);
	}
}

// 編集・プレイするステージを切り替える
void GameScene::SwitchStage(int stageIndex){
	if(!StageInfo::IsValidStageIndex(stageIndex)){
		return;
	}

	// シーンが作り直されても同じステージから始めるよう、シーンをまたいで残る値にも書き込む
	StageInfo::currentStageIndex = stageIndex;
	railEditor_->SetStageIndex(stageIndex);
	targetManager_->SetStageIndex(stageIndex);
	enemyManager_->SetStageIndex(stageIndex);
	// 飛んでいるサブウェポンの弾は前のステージの的の番号を狙っているため消す
	homingShotManager_->Clear();

	// Playから戻ったときに選び直すレール・制御点は前のステージのものなので、切り替えた先の0番のレールにする
	editRailIndex_ = 0;
	editPointIndex_ = -1;
	// 通ったチェックポイントは前のステージのレールのものなので忘れる
	checkpoint_ = Checkpoint{};

	// 的をすべて復活させたため、鍵の的があるレールは出ていない状態にすぐ戻す
	ApplyRailLocks(true);
	ResetOtherStageRailLocks();
	// 乗ったレールの記録は前のステージのレールのものなので、切り替えた先のレールの本数で作り直す
	riddenRails_.assign(static_cast<size_t>(railEditor_->GetRailCount()),false);
	resultPassedRailTs_.assign(static_cast<size_t>(railEditor_->GetRailCount()),kNotRiddenRailT);
}

// 今のステージ以外のレールの出方を、そのステージの鍵の的がすべて残っている状態にする
// 今のステージ以外の的は壊せないため、ステージを切り替えたときとやり直すときに1回求めれば足りる
void GameScene::ResetOtherStageRailLocks(){
	std::vector<bool> stageLockedRails;
	for(int stage = 0; stage < StageInfo::kStageCount; ++stage){
		if(stage == railEditor_->GetStageIndex()){
			continue;
		}
		stageLockedRails.assign(static_cast<size_t>(railEditor_->GetStageRailCount(stage)),false);
		targetManager_->FillStageLockedRails(stage,stageLockedRails);
		// ボスのいるステージの、2形態目で現れる輪は、ほかのステージから見えるときも出ていない状態にする
		const int phase2RailIndex = boss_->GetPhase2RailIndex();
		if(stage == StageInfo::kFinalStageIndex && phase2RailIndex >= 0 && phase2RailIndex < static_cast<int>(stageLockedRails.size())){
			stageLockedRails[phase2RailIndex] = true;
		}
		railEditor_->ResetStageRailLocks(stage,stageLockedRails);
	}
}

// 出発の演出が動かす・参照するものをまとめる
DepartureContext GameScene::MakeDepartureContext() const{
	DepartureContext context;
	context.player = player_.get();
	context.railEditor = railEditor_.get();
	context.startPlatform = startPlatform_.get();
	context.inkEffect = inkEffect_.get();
	context.screenImpact = screenImpact_.get();
	context.sceneManager = sceneManager_;
	context.camera = CameraManager::GetInstance()->GetCamera(kDefaultCameraName);
	return context;
}

// レールに乗り込んで「GO!」でプレイを始める瞬間の演出
// 足元から輪とインクのしぶきを広げ、足元には大きなインクの跡を残し、高く飛び散ったしぶきは台に落ちたところに跡を残す
void GameScene::PlayBoardedEffects(const Vector3& boardedPos){
	startPlatform_->EmitLaunchRing(boardedPos);
	startPlatform_->PaintInk(boardedPos,kLaunchInkRadius);
	inkEffect_->EmitInkSplash(boardedPos,kWorldUp,kLaunchSplashCount);
	inkEffect_->EmitLaunchBurst(boardedPos,kLaunchBurstCount);
}

// ゴールの的を壊して大ジャンプでスタート台へ戻ってきたときに、ステージを始め直し、着地の演出を出す
void GameScene::RestartFromReturnJump(const Vector3& landedPos){
	// 新しく始め直すため、通ったチェックポイントも忘れ、残機も満タンに戻す
	checkpoint_ = Checkpoint{};
	lives_ = kMaxLives;
	boss_->Reset();
	// 的・敵・レールの塗り・ゴールの的などを初期状態に戻し、プレイヤーをスタート台の上に立たせる
	// (演出・画面の揺れもここで消えるため、着地の演出はこの後に出す)
	ResetPlayState();
	// タイトルを飛ばし、出発ゲートを閉じてスタート台の上を動ける段階から始める
	startSequence_->StartFromStandby();

	PlayReturnLandEffects(landedPos);
}

// 大ジャンプでスタート台に着地した瞬間の演出
// 着地点から輪とインクのしぶきを広げて台にインクの跡を残し、一瞬動きを止めて画面を揺らし、着地点を中心に放射ブラーをかける
void GameScene::PlayReturnLandEffects(const Vector3& landedPos){
	PlayBoardedEffects(landedPos);
	screenImpact_->Trigger(kReturnLandHitStopDuration,kReturnLandShakeAmplitude,kReturnLandShakeDuration);
	if(Camera* activeCamera = CameraManager::GetInstance()->GetActiveCamera()){
		Application::GetInstance()->TriggerRadialBlur(CameraPoseMath::WorldToScreenUv(landedPos,activeCamera->GetViewProjectionMatrix()),kReturnLandRadialBlurWidth,kReturnLandRadialBlurDuration);
	}
}

// 最後のステージ(プレイ会用の設定では、そのとき遊ぶステージ)のゴールの的を壊し、大ジャンプでスタート台に着地したときに、着地の演出を出してクリア画面へ移るのを待ち始める
void GameScene::StartStageClear(const Vector3& landedPos){
	isStageCleared_ = true;
	stageClearTimer_ = 0.0f;
	stageClearDuration_ = kStageClearDuration;
	PlayReturnLandEffects(landedPos);
}

// ボスを倒した瞬間に、倒した演出を出してクリア画面へ移るのを待ち始める
// まず一瞬動きを止めて画面を小さく揺らし続け、体が弾けるまでの溜めにする(弾ける演出は UpdateBossDefeat() で出す)
void GameScene::StartBossDefeat(){
	RecordStageClear();
	isStageCleared_ = true;
	stageClearTimer_ = 0.0f;
	stageClearDuration_ = kBossDefeatClearDuration;
	bossDefeatBurstTimer_ = 0.0f;
	bossDefeatBurstCount_ = 0;
	// プレイ中のBGMは、倒した演出の間に少しずつ小さくして消す
	startSequence_->BeginGameplayBgmFade();

	inkEffect_->EmitTargetBreak(boss_->GetPosition());
	screenImpact_->Trigger(kBossDefeatHitStopDuration,kBossDefeatShakeAmplitude,kBossDefeatShakeDuration);
	// 付いている枠の力も、ステージが終わったため消す(画面のまわりの枠・札は、はじけるように消える)
	frameChoice_->Release();
}

// ボスを倒してから体が消えるまでの演出を進める
// 体を震わせながら、体の表面のあちこちから小さな破片を続けて出し、決めた時間がたったら大きく弾けさせて体を消し、「STAGE CLEAR!」を出す
void GameScene::UpdateBossDefeat(){
	if(!boss_->IsShown()){
		return;
	}
	boss_->UpdateDefeated(kDeltaTime);
	const Vector3 bossPosition = boss_->GetPosition();

	// 小さな破片は、出すたびに体の周りを回しながら上下にも振った位置から出す
	bossDefeatBurstTimer_ += kDeltaTime;
	if(bossDefeatBurstTimer_ >= kBossDefeatBurstInterval){
		bossDefeatBurstTimer_ -= kBossDefeatBurstInterval;
		const float angle = static_cast<float>(bossDefeatBurstCount_) * kBossDefeatBurstAngleStep;
		const Vector3 direction = Normalize(Vector3{std::cos(angle), std::sin(angle * kBossDefeatBurstHeightRate), std::sin(angle)});
		inkEffect_->EmitTargetBreak(bossPosition + direction * boss_->GetBodyRadius());
		++bossDefeatBurstCount_;
	}

	// 体が弾ける瞬間:ゴールの的を壊したときと同じ作りの大きな破片・しぶき・閃光を出し、一瞬動きを止めて画面を大きく揺らし、ボスを中心に放射ブラーをかける
	if(stageClearTimer_ >= kBossDefeatVanishTime){
		boss_->Vanish();
		inkEffect_->EmitGoalBreak(bossPosition);
		screenImpact_->Trigger(kGoalBreakHitStopDuration,kGoalBreakShakeAmplitude,kGoalBreakShakeDuration);
		if(Camera* activeCamera = CameraManager::GetInstance()->GetActiveCamera()){
			Application::GetInstance()->TriggerRadialBlur(CameraPoseMath::WorldToScreenUv(bossPosition,activeCamera->GetViewProjectionMatrix()),kGoalBreakRadialBlurWidth,kGoalBreakRadialBlurDuration);
		}
		stageClearUI_->Begin();
	}
}

// 着地の演出を見せ終えたら、結果を書き込んでクリア画面へ移る
// シーンが作り直される前に、クリア画面で出す結果を書き込んでおく
void GameScene::UpdateStageClear(){
	const bool wasWaiting = stageClearTimer_ < stageClearDuration_;
	stageClearTimer_ += kDeltaTime;
	if(wasWaiting && stageClearTimer_ >= stageClearDuration_){
		WriteStageResult();
		sceneManager_->ChangeScene("CLEAR",GetTransitionStyle(kClearTransitionKey));
	}
}

// ボスが2形態目に変わり始めた瞬間の演出
// ボスから破片としぶきを飛ばし、一瞬動きを止めて画面を揺らし、ボスを中心に放射ブラーをかけ、しばらくゲームをゆっくりにして「まだ終わらない!!」を出す
// 内側の輪は、ApplyRailLocks() がボスの形態を見て、このフレームから管を伸ばして出す
void GameScene::StartBossPhaseChange(){
	const Vector3 bossPosition = boss_->GetPosition();
	inkEffect_->EmitGoalBreak(bossPosition);
	screenImpact_->Trigger(kGoalBreakHitStopDuration,kGoalBreakShakeAmplitude,kGoalBreakShakeDuration);
	if(Camera* activeCamera = CameraManager::GetInstance()->GetActiveCamera()){
		Application::GetInstance()->TriggerRadialBlur(CameraPoseMath::WorldToScreenUv(bossPosition,activeCamera->GetViewProjectionMatrix()),kGoalBreakRadialBlurWidth,kGoalBreakRadialBlurDuration);
	}
	bossPhaseSlowTimer_ = kBossPhaseChangeSlowDuration;
	bossPhaseBannerUI_->Begin();
}

// ボスの輪を塗り返す攻撃を、輪の色・被弾・飛び移り方の案内に反映する
void GameScene::UpdateBossRingAttack(bool isOnBossLoop,float deltaTime){
	// 輪の色は毎フレーム元に戻してから、予告・攻撃中の輪だけ色を寄せる(予告は白く点滅、攻撃中は赤)
	railEditor_->ClearRailTints();
	const Boss::RingAttackState ringState = boss_->GetRingAttackState();
	const int ringRailIndex = boss_->GetRingAttackRailIndex();
	const bool isRingAttacking = boss_->IsActive() && ringState != Boss::RingAttackState::None;
	const int activeRailIndex = railEditor_->GetActiveRailIndex();
	if(isRingAttacking){
		railEditor_->SetRailTint(ringRailIndex,boss_->GetRingAttackColor(),boss_->GetRingAttackTintRate());

		// 攻撃中の輪に乗っている間は、敵のインクに浸かっているものとして体力が減り続ける(跳ねていても輪の上にいるものとする。無敵時間に関係なく減る)
		if(ringState == Boss::RingAttackState::Danger && isOnBossLoop && activeRailIndex == ringRailIndex){
			player_->TakeContinuousDamage(boss_->GetRingDamagePerSecond(),deltaTime);
		}
	}

	// 輪から輪へ飛び移ったことがあるかを覚える(乗っている輪の番号が、前のフレームの輪から変わったら飛び移った)
	if(isOnBossLoop){
		if(lastBossLoopRailIndex_ >= 0 && lastBossLoopRailIndex_ != activeRailIndex){
			hasSwitchedBossRing_ = true;
		}
		lastBossLoopRailIndex_ = activeRailIndex;
	} else{
		lastBossLoopRailIndex_ = -1;
	}

	// 予告が始まった瞬間に、まだ輪から輪へ飛び移ったことが無ければ、飛び移り方の案内を出す
	if(isRingAttacking && !wasBossRingAttacking_ && !hasSwitchedBossRing_){
		bossRingHintUI_->Begin();
	}
	wasBossRingAttacking_ = isRingAttacking;
}

// クリア画面で出す結果を書き込む(クリアしたときに残したステージごとの結果の合計にする)
void GameScene::WriteStageResult(){
	StageResult::CalculateTotal();
}

// 今のステージをクリアしたことにし、そのステージの結果を残す
// クリアした後は的・連鎖数を初期状態に戻して次のステージを始めるため、戻す前のこの時点の値を残しておく
void GameScene::RecordStageClear(){
	const int stageIndex = railEditor_->GetStageIndex();
	StageInfo::clearedStages[stageIndex] = true;
	StageResult::RecordStage(stageIndex,targetManager_->GetDestroyedCount(),CountResultTargets(),comboCounter_->GetMaxCombo());
}

// クリアした結果として数える的の総数を求める
// 分かれ道のあるステージ(ステージ3)では、通らなかった道の的まで数えると、通った道の的を全部壊しても 100% にならない
// そこで、的ごとに一番近いレール(鍵の的が残っていて出ていないレールも含める)の上で一番近い位置をその的の場所とし、
// そのレールでその位置まで進んだ(通り過ぎた)的と、壊した的だけを数える
// 分かれ道のレールはそのまま片方の道として続くため、レールに乗ったかだけでなく、どこまで進んだかで見る(途中で別のレールへ移ったら、その先の的は数えない)
// 壊した的は必ず数えるため、壊した数が総数を超えることはない
// 的の数×レールの本数だけ一番近い位置を探すため、毎フレームではなくクリアした瞬間に1回だけ求める
int GameScene::CountResultTargets() const{
	const std::vector<bool> aliveStates = targetManager_->GetAliveStates();
	int count = 0;
	for(int i = 0; i < static_cast<int>(aliveStates.size()); ++i){
		if(!aliveStates[i]){
			++count;
			continue;
		}
		const RailEditor::NearestRailResult nearest = railEditor_->FindNearestRail(targetManager_->GetTargetPosition(i),-1,true);
		if(nearest.railIndex >= 0 && nearest.railIndex < static_cast<int>(resultPassedRailTs_.size()) && resultPassedRailTs_[nearest.railIndex] >= nearest.t){
			++count;
		}
	}
	return count;
}

// 最後のステージへ続く通路の壁が壊れた瞬間の演出
// 壁を消し、壁の中心から壁と同じ色の大きな破片を飛ばし、高く飛び散らせたしぶきは台に落ちたところに跡を残す
// 演出を見せている最中なら、一瞬動きを止めて画面を揺らし、壊れた手応えを見せる
void GameScene::PlayBarrierBreakEffects(int stageIndex,bool isShown){
	startPlatform_->ReleaseBarrierHold();
	const Vector3 barrierCenter = startPlatform_->GetBarrierCenter(stageIndex);
	inkEffect_->EmitBarrierBreak(barrierCenter,startPlatform_->GetBarrierColor(stageIndex));
	inkEffect_->EmitLaunchBurst(barrierCenter,kBarrierBurstCount);
	if(isShown){
		screenImpact_->Trigger(kBarrierBreakHitStopDuration,kBarrierBreakShakeAmplitude,kBarrierBreakShakeDuration);
	}
}
