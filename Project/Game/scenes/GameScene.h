#pragma once

#include "systems/BaseScene.h"
#include "systems/SceneTransition.h"
#include "MyMath.h"
#include <memory>
#include <string>
#include <vector>

// 前方宣言
namespace Engine{
	class Camera;
	class Input;
	class Obj3dCommon;
	class SpriteCommon;
	class Skybox;
	class SkyboxCommon;
}
class RailEditor;
class StartSequence;
class Ground;
class Sun;
class StartPlatform;
class Player;
class RailCamera;
class ScreenImpact;
class DebugTopCamera;
class PlayerBulletManager;
class HomingShotManager;
class InkTank;
class TargetManager;
class GoalTarget;
class Boss;
class MidBoss;
class EnemyManager;
class Reticle;
class InkGauge;
class InkEffectManager;
class ComboCounter;
class StageHUD;
class StageClearUI;
class BossHpGauge;
class StageLockedNotice;
class TutorialHints;
class FrameTutorialHints;
class FrameCutIn;
class RailSwitchPrompt;
class KeyTargetMarker;
class SpeedLines;
class DamageInkEffect;
class HelpOverlay;
class DepartureDirector;
class ReturnJump;
class BarrierBreakCutscene;
class FrameChoice;
struct DepartureContext;

/// <summary>
/// ゲームシーン
/// ステージ開始演出(タイトル)からプレイ、クリア・ゲームオーバーへの遷移までを管理する。
/// プレイヤー・カメラ・弾・的・敵などの処理はそれぞれのクラスに任せ、このクラスは呼び出す順番と、
/// Edit / Play モードの切り替え、勝敗判定、デバッグ表示を担当する。
/// </summary>
class GameScene : public BaseScene{
public:
	GameScene();
	~GameScene() override;

	// シーンの初期化
	void Initialize(Engine::Obj3dCommon* object3dCommon,Engine::Input* input,Engine::SpriteCommon* spriteCommon) override;
	// シーンの終了処理
	void Finalize() override;
	// シーンの更新処理
	void Update() override;
	// シーンの描画処理
	void Draw() override;

private:
	// ゲームを初期状態(レール先頭)から始め直す
	// Playに入った瞬間と、レールから落ちたときのリスタートで共通して使う
	void ResetPlayState();
	// Editモードで、前回のPlayで壊した的・倒した敵・塗ったレールと台・開けたゲート・クリアしたステージを、Playする前の状態に戻す
	void ResetForEdit();
	// タイトル・スタート演出を始め、デバッグ用の設定に合わせてレールへ乗せる(Playに入った瞬間とRキーのやり直しで共通して使う)
	void StartPlaySequence();
	// ゲームオーバー画面でコンティニューを選んだときに、タイトル・スタート台を飛ばして最後に通ったチェックポイントから始める
	void StartFromContinuePoint();
	// Playに入ったときに覚えておいた制御点の位置からレールに乗せる(途中からPlayするとき用)
	void BoardAtPlayStartPoint();
	// レールを進んでいる間に、チェックポイントの制御点を通ったら、その位置と壊した的を覚えておく
	void UpdateCheckpoint();
	// レールを進んでいる間に、枠を出す制御点を通ったら、その制御点に設定した左右の枠を出す
	void UpdateFrameChoiceTrigger();
	// 最後に通ったチェックポイントの位置からレールに乗せ、壊した的をチェックポイントを通った時点の状態に戻す
	void RespawnAtCheckpoint();
	// 暗転で画面を覆っている間に、最後に通ったチェックポイント(通っていなければスタート台)からやり直す
	void RestartAfterMiss();
	// 落下・体力切れで残機を1つ減らし、残っていればやり直し、尽きたらやられ演出を始める
	void LoseLife();
	// 残機が尽きたときのやられ演出を始める(自機がピンクのインクになって弾け、周りがスローになる)
	void StartDefeat();
	// やられ演出を進め、終わったらゲームオーバー画面へ移る
	void UpdateDefeat();
	/// <summary>
	/// 鍵の的が残っていて出ていないレールを求め、レールの描き方と着地できるレールに反映する
	/// </summary>
	/// <param name="isInstant">true なら管を伸ばす演出を飛ばしてすぐに反映する(リスタート・チェックポイントからのやり直し用)</param>
	void ApplyRailLocks(bool isInstant);
	/// <summary>
	/// 編集・プレイするステージを切り替える(レール・的・敵のエディターを同じステージに合わせ、的・敵・レールの出方を初期状態に戻す)
	/// </summary>
	/// <param name="stageIndex">切り替えるステージの番号(0始まり)</param>
	void SwitchStage(int stageIndex);
	// 今のステージ以外のレールの出方を、そのステージの鍵の的がすべて残っている状態にする(スタート台の上から全ステージのレールを見せるため)
	void ResetOtherStageRailLocks();
	// 遠くの物を空の色に溶け込ませる距離を、全オブジェクト共通の設定にする(Play中だけ溶け込ませ、Edit中は溶け込ませない)
	void UpdateSceneDistanceFade();

	// 出発の演出が動かす・参照するもの(GameScene が持つもの)をまとめる
	DepartureContext MakeDepartureContext() const;

	/// <summary>
	/// レールに乗り込んで「GO!」でプレイを始める瞬間の演出(足元の輪・インクの跡・しぶき)
	/// 歩いて乗り込んだときと、出発の演出がレールへ乗せ終えたときで共通して使う
	/// </summary>
	/// <param name="boardedPos">乗り込んだ位置</param>
	void PlayBoardedEffects(const Engine::Vector3& boardedPos);

	/// <summary>
	/// 最後のステージ以外のゴールの的を壊して大ジャンプでスタート台へ戻ってきたときに、ステージを始め直し、着地の演出を出す
	/// 的・敵・レールを初期状態に戻し、タイトルを飛ばしてスタート台の上を動ける段階(次のステージのゲートを選べる)から始める
	/// </summary>
	/// <param name="landedPos">着地した位置</param>
	void RestartFromReturnJump(const Engine::Vector3& landedPos);

	/// <summary>
	/// 大ジャンプでスタート台に着地した瞬間の演出(足元の輪・インクの跡・しぶき、画面の揺れ、放射ブラー)
	/// </summary>
	/// <param name="landedPos">着地した位置</param>
	void PlayReturnLandEffects(const Engine::Vector3& landedPos);

	/// <summary>
	/// 最後のステージのゴールの的を壊し、大ジャンプでスタート台に着地したときに、着地の演出を出してクリア画面へ移るのを待ち始める
	/// </summary>
	/// <param name="landedPos">着地した位置</param>
	void StartStageClear(const Engine::Vector3& landedPos);
	// ボスを倒した瞬間に、倒した演出を出してクリア画面へ移るのを待ち始める
	void StartBossDefeat();
	// ボスを倒してから体が消えるまでの演出(体を震わせて小さな破片を続けて出し、最後に大きく弾けさせて「STAGE CLEAR!」を出す)を進める
	void UpdateBossDefeat();
	// ボスが2形態目に変わり始めた瞬間の演出(破片・ヒットストップ・揺れ・放射ブラー・スロー・「まだ終わらない!!」)を出す
	void StartBossPhaseChange();
	// ボスの輪を塗り返す攻撃を、輪の色・被弾・飛び移り方の案内に反映する
	void UpdateBossRingAttack(bool isOnBossLoop,float deltaTime);
	// 着地の演出を見せ終えたら、結果を書き込んでクリア画面へ移る
	void UpdateStageClear();
	// クリア画面で出す結果(壊した的の数・最大連鎖数)を書き込む(シーンが作り直される前、的・連鎖数を初期状態に戻す前に呼ぶ)
	void WriteStageResult();
	// 今のステージをクリアしたことにし、そのステージの結果(壊した的の数・最大連鎖数)を残す(的・連鎖数を初期状態に戻す前に呼ぶ)
	void RecordStageClear();

	/// <summary>
	/// 最後のステージへ続く通路の壁が壊れた瞬間の演出(壁を消し、破片・インクのしぶきを飛ばす)
	/// </summary>
	/// <param name="stageIndex">壊れた壁のステージの番号</param>
	/// <param name="isShown">演出を見せている最中か(飛ばしたときは画面を揺らさない)</param>
	void PlayBarrierBreakEffects(int stageIndex,bool isShown);

	// マウスカーソルの表示/非表示を切り替える
	void UpdateCursorVisibility(bool isPlayMode);

	// プレイ中のゲーム処理(レール進行・カメラ・プレイヤー・敵・弾・的・勝敗判定)
	void UpdateGameplay();

	// --- UpdateGameplay() から順番に呼ぶ、1フレームのゲーム処理の各段階 ---

	// UpdateGameplay() の1フレームの間だけ、各段階の間で受け渡す値(求めた段階が書き込み、後の段階が読む)
	struct GameplayFrame{
		bool isPlayMode = false;         // Playモードか
		bool isGameplayActive = false;   // レール進行・射撃・勝敗判定を動かす、プレイ中か
		bool isPlayerMovable = false;    // 開始演出のうち、スタート台の上を自由に動ける段階か
		float worldDeltaTime = 0.0f;     // ゆっくりにする演出を掛けた、ゲームの中で進める時間(秒)
		float enemyDeltaTime = 0.0f;     // 雑魚敵・中ボス・ボスを進める時間(秒)
		bool isRidingRail = false;       // レールを進んでいる間か
		bool isOnBossLoop = false;       // ボスの周りを回るループするレールに乗っているか
		bool hasEnemyPower = false;      // 敵に枠の力が付いているか
		bool hasFiredMainShot = false;   // このフレームでメインの弾を撃ったか
		bool hasFiredHomingShot = false; // このフレームでサブウェポンを撃ったか
		bool hasBrokenGoal = false;      // このフレームでゴールの的・中ボスを倒したか
		bool hasDefeatedBoss = false;    // このフレームでボスを倒したか
		bool isKeyTargetNear = false;    // レールを進んでいる間に、生きている鍵の的が近くにあるか
	};

	// Playの開始・終了を見つけて切り替え、確認用のRキーを受け付ける
	void UpdatePlayModeChange(bool isPlayMode);
	// Playに入った瞬間に、ゲームを初期状態から始める(コンティニューのときは最後に通ったチェックポイントから始める)
	void EnterPlayMode();
	// PlayからEditモードへ戻った瞬間に、進めていた演出・出ていた物を止めて、Play前の編集の状態に戻す
	void LeavePlayMode();
	// Play中に、タイトルから最初からやり直す(確認用のRキー)
	void RestartFromTitle();
	// 開始演出を進め、出発ゲートを開け始めたらステージの切り替えと出発の演出の準備をする
	void UpdateStartSequence();
	// 演出でゲームをゆっくりにする割合をまとめ、ゲームの中で進める時間(秒)を求める
	float UpdateWorldDeltaTime(bool isGameplayActive);
	// レールの進行と、通ったところの塗り・チェックポイント・枠・ボスの輪に乗ったときの処理
	void UpdateRailRiding(GameplayFrame& frame);
	// 照準とプレイ用カメラの更新
	void UpdatePlayCamera(const GameplayFrame& frame);
	// 復活の演出を進め、プレイヤーを今の位置と照準の向きに合わせる
	void UpdatePlayerPose(const GameplayFrame& frame);
	// 出発・スタート台へ戻る大ジャンプ・通路の壁を壊す演出と、クリア画面へ移るまでの待ち時間を進める
	void UpdateCutscenes(bool isPlayMode);
	// 演出が画を決めている間は、その画でカメラを上書きし、最後に画面の揺れを足す
	void ApplyDirectedCamera(bool isPlayMode);
	// 雑魚敵の更新
	void UpdateEnemies(GameplayFrame& frame);
	// 敵弾とプレイヤーの当たり判定と、無敵時間・体力の回復
	void UpdatePlayerDamage();
	// プレイヤーの移動(ジャンプ+WASD移動)と、落ちたとき・レールへ乗り込んだときの処理
	void UpdatePlayerMovement(const GameplayFrame& frame);
	// メインの弾・サブウェポンの発射と、インクタンク・飛んでいる弾の更新
	void UpdateShooting(GameplayFrame& frame);
	// メインの弾の発射処理
	void UpdateMainShot(GameplayFrame& frame);
	// サブウェポン(Q)の発射処理
	void UpdateHomingShot(GameplayFrame& frame);
	// 戦いの途中で出す枠の更新と、選んだ枠・敵に付いた枠の演出
	void UpdateFrameChoice(const GameplayFrame& frame);
	// 連鎖数・的・サブウェポンの弾の更新と、壊れた的の演出
	void UpdateTargets(const GameplayFrame& frame);
	// ゴールの的・中ボスの更新と、倒したときのクリアの処理
	void UpdateGoalAndMidBoss(GameplayFrame& frame);
	// 最後のステージのボスの更新と、形態が変わったとき・倒したときの処理
	void UpdateBoss(GameplayFrame& frame);
	// 鍵の的を壊して出たレールの反映と、レールが出たことを見せる演出
	void UpdateUnlockedRails();
	// 雑魚敵への被弾判定と、弾が当たったことを伝える演出
	void UpdateHitResults(const GameplayFrame& frame);
	// 狙えているものが弾の届く距離にあるかを調べ、レティクルの色に反映する
	void UpdateReticleAim();
	// インクの演出・スピード線・体力の表現・インクのゲージの更新
	void UpdateEffects(const GameplayFrame& frame);
	// 残機・体力ゲージなどの画面の表示と、鍵の的の目印の更新
	void UpdateHud(GameplayFrame& frame);
	// 枠の遊び方の案内と、操作の案内の更新
	void UpdateTutorial(const GameplayFrame& frame);
	// 鍵の的を壊して出たレールへの、飛び移り方の案内の更新
	void UpdateRailSwitchPrompt(const GameplayFrame& frame);

	/// <summary>
	/// レティクルの線(カメラの前方へ伸ばした線)の上で狙えている的・敵・ゴールの的・ボス・中ボスのうち、一番手前のものの奥行きを求める
	/// 弾を撃つ点の奥行きと、レティクルの中心を赤くするかの判定で、同じ求め方を使う
	/// </summary>
	/// <param name="cameraPos">カメラの位置</param>
	/// <param name="cameraForward">カメラの前方ベクトル(正規化済み)</param>
	/// <param name="minDistance">探すものの、カメラの前方に沿った距離の下限(これより手前のものは無視する)</param>
	/// <param name="outDistance">一番手前のものの、カメラの前方に沿った距離(ボス・中ボスは体の手前の面まで)</param>
	/// <returns>どれかを狙えているときtrue</returns>
	bool FindNearestAimedDistance(const Engine::Vector3& cameraPos,const Engine::Vector3& cameraForward,float minDistance,float& outDistance) const;

	/// <summary>
	/// 最初に飛び移り方の案内を出したときだけ、ゲームをゆっくりにする(前のフレームで案内を出した側から決める)
	/// 飛び移るか、飛び移れなくなるか、最大の時間がたったら元の速さへ戻す
	/// </summary>
	/// <param name="isGameplayActive">プレイ中か(プレイ中でなければゆっくりにしない)</param>
	void UpdateRailSwitchSlow(bool isGameplayActive);

#ifdef USE_IMGUI
	// レール・プレイヤー・敵の状態確認用のデバッグウィンドウを表示する(Playモード中も含めて常に表示する)
	void ShowStatusWindow();
	// Editモード中の編集用パネル(エディターの選択パネル・デバッグ用のメインウィンドウ・ポストプロセス)を表示する
	void ShowEditorPanels();
	// 上部ツールバーのMuteの横に、Skip Titleの切り替えとReset Playのボタンを足す
	void ShowToolbarItems();
	// 操作するエディターの選択パネル(Undo/Redo・まとめて保存・未保存の一覧も含む)を表示する
	void ShowEditorSelector();
	// デバッグ用のメインウィンドウの中身(開始設定・演出の切り替えとプレビュー・カメラ・ライティング)を表示する
	void ShowDebugPanelContents(Engine::Camera* activeCamera);
#endif

	// 外部から受け取るポインタ
	Engine::Obj3dCommon* object3dCommon_ = nullptr;
	Engine::Input* input_ = nullptr;
	Engine::SpriteCommon* spriteCommon_ = nullptr;

	// スカイボックス
	std::unique_ptr<Engine::SkyboxCommon> skyboxCommon_;
	std::unique_ptr<Engine::Skybox> skybox_;

	// レールエディター
	std::unique_ptr<RailEditor> railEditor_;

	// 簡易的な地面
	std::unique_ptr<Ground> ground_;

	// 最初のレールの手前に置くスタート台
	std::unique_ptr<StartPlatform> startPlatform_;

	// 太陽(見た目は持たない光源)
	std::unique_ptr<Sun> sun_;

	// プレイヤー
	std::unique_ptr<Player> player_;

	// レール追従カメラ(プレイ用カメラ)
	std::unique_ptr<RailCamera> railCamera_;
	// 衝撃の瞬間の画面演出(ヒットストップと画面の揺れ)
	std::unique_ptr<ScreenImpact> screenImpact_;

	// 俯瞰デバッグカメラ
	std::unique_ptr<DebugTopCamera> debugTopCamera_;

	// プレイヤーの弾
	std::unique_ptr<PlayerBulletManager> bulletManager_;
	// サブウェポン(Q)の弾(押した瞬間に画面に映っている近くの的へ、背中から3発飛ばす)
	std::unique_ptr<HomingShotManager> homingShotManager_;
	// メインの弾とサブウェポンで使うインクタンク
	std::unique_ptr<InkTank> inkTank_;

	// 的
	std::unique_ptr<TargetManager> targetManager_;

	// ゴールの的(ゴールのレールに乗ると現れて先を並走し、壊すとステージクリア)
	std::unique_ptr<GoalTarget> goalTarget_;
	// 最後のステージのボス(ループするレールの輪の中心に浮かび、倒すとクリア画面へ移る)
	std::unique_ptr<Boss> boss_;
	// ステージ3の中ボス(ゴールのレールに乗ると、ゴールの的の代わりに現れて先を飛びながら撃ってくる。倒すとステージクリア)
	std::unique_ptr<MidBoss> midBoss_;
	// 前のフレームで、ボスのいるステージのループするレールに乗っていたか(乗った瞬間に照準をボスへ向ける)
	bool wasOnBossLoop_ = false;
	// ボスが2形態目に変わったときに出す「まだ終わらない!!」と、輪を塗り返す予告のときに出す飛び移り方の案内
	std::unique_ptr<StageClearUI> bossPhaseBannerUI_;
	// ボスの体力ゲージ(画面の上に出す)
	std::unique_ptr<BossHpGauge> bossHpGauge_;
	// ボスを倒してから体が消えるまでの、次の小さな破片を出すまでの経過時間(秒)と、出した回数(出す位置を回数でずらす)
	float bossDefeatBurstTimer_ = 0.0f;
	int bossDefeatBurstCount_ = 0;
	std::unique_ptr<StageClearUI> bossRingHintUI_;
	// ボスが2形態目に変わった直後の、ゲームをゆっくりにしておく残り時間(秒。実際の時間)
	float bossPhaseSlowTimer_ = 0.0f;
	// 前のフレームで、ボスが輪を塗り返す攻撃(予告を含む)をしていたか(始まった瞬間に飛び移り方の案内を出す)
	bool wasBossRingAttacking_ = false;
	// 前のフレームで乗っていたボスの輪のレールの番号(-1: 乗っていなかった)と、今回のプレイで輪から輪へ飛び移ったことがあるか(飛び移ったら案内を出さない)
	int lastBossLoopRailIndex_ = -1;
	bool hasSwitchedBossRing_ = false;

	// 雑魚敵
	std::unique_ptr<EnemyManager> enemyManager_;

	// ステージ開始演出(タイトル → カメラの回り込み → スタート台で準備 → 出発ゲートを開ける → レールへ乗り込む → プレイ)
	std::unique_ptr<StartSequence> startSequence_;
	// 出発の演出(スタート台からステージのレールへ移るときの演出。ImGui で切り替える)
	std::unique_ptr<DepartureDirector> departureDirector_;
	// ゴールの的を壊したあと、大ジャンプでスタート台へ戻る演出
	std::unique_ptr<ReturnJump> returnJump_;
	// 大ジャンプでスタート台に着地した後、クリアしたステージの通路の壁を壊して見せる演出
	std::unique_ptr<BarrierBreakCutscene> barrierCutscene_;

	// 画面中央固定のレティクル(照準)
	std::unique_ptr<Reticle> reticle_;
	// レティクルの右横に出す、インクタンクの残りのゲージ
	std::unique_ptr<InkGauge> inkGauge_;

	// インクのしぶき・的の破片・撃破時の閃光の演出
	std::unique_ptr<InkEffectManager> inkEffect_;

	// 的を続けて壊したときの連鎖数
	std::unique_ptr<ComboCounter> comboCounter_;

	// プレイ中の画面表示(残機・壊した的の数・連鎖数)
	std::unique_ptr<StageHUD> stageHUD_;

	// ゴールの的を壊したときに出す「STAGE CLEAR!」の表示
	std::unique_ptr<StageClearUI> stageClearUI_;
	// ゴールの的が現れたときに出す「撃ちまくれ!!!」の表示(「STAGE CLEAR!」と同じ出し方)
	std::unique_ptr<StageClearUI> goalBannerUI_;
	// 前のフレームでゴールの的が現れていたか(現れた瞬間に「撃ちまくれ!!!」を出す)
	bool wasGoalTargetAppeared_ = false;
	// 枠を選んだとき・選ばなかった枠の力が敵に付いたときに、画面を斜めに横切るカットイン
	std::unique_ptr<FrameCutIn> frameCutIn_;

	// プレイ会用の設定のときに、遊べないステージのゲートの前で出す「いまは遊べないよ!!」の表示
	std::unique_ptr<StageLockedNotice> stageLockedNotice_;

	// 場面ごとに画面の上に出す操作の案内(チュートリアル)
	std::unique_ptr<TutorialHints> tutorialHints_;
	// 枠の遊び方の案内(枠を出すステージ2のチュートリアル。操作の案内と同じ場所に出す)
	std::unique_ptr<FrameTutorialHints> frameTutorialHints_;

	// 鍵の的を壊して出たレールへ飛び移れるときに、そのレールがある側に出す「A + SPACE」「D + SPACE」の案内
	std::unique_ptr<RailSwitchPrompt> railSwitchPrompt_;
	// 最初の鍵の的に気づいてもらうために、その上に出す「▼」の目印
	std::unique_ptr<KeyTargetMarker> keyTargetMarker_;
	// 今回のプレイで鍵の的を1つでも壊したか(壊したら、鍵の的の目印はもう出さない。タイトルから始め直すと忘れる)
	bool hasDestroyedFirstKeyTarget_ = false;
	// 今のステージのレールごとに、今回のプレイで乗ったか(乗ったことのある鍵のレールには、飛び移り方の案内を出さない)
	std::vector<bool> riddenRails_;
	// 前のフレームで飛び移り方の案内を出した側(右: 1、左: -1、無い: 0。スローを始めるか・やめるかの判定に使う)
	int lastRailSwitchSide_ = 0;
	// 最初に飛び移り方の案内を出したときだけ、ゲームをゆっくりにする(タイトルから始め直すまで、もう一度はしない)
	bool hasPlayedRailSwitchSlow_ = false;
	// 飛び移り方の案内に合わせて、ゲームをゆっくりにしている最中か
	bool isRailSwitchSlowActive_ = false;
	// ゆっくりにし始めてからの経過時間(秒。ゆっくりにしていない、実際の時間で数える)
	float railSwitchSlowTimer_ = 0.0f;
	// 今のゲームの進む速さ(通常の何倍か。ゆっくりにするときも戻すときも、少しずつ変える)
	float railSwitchTimeScale_ = 1.0f;

	// レールを進んでいる間に出すスピード線
	std::unique_ptr<SpeedLines> speedLines_;

	// 戦いの途中で目の前に出す枠(撃って選んだ枠の力はプレイヤーに、選ばなかった枠の力は敵に付く)
	std::unique_ptr<FrameChoice> frameChoice_;
	// 最後に通ったことを覚えている、枠を出す制御点のレールと制御点(同じ制御点で枠を何度も出さないようにする)
	int lastFrameChoiceRailIndex_ = -1;
	int lastFrameChoicePointIndex_ = -1;
	// 乗っているレールで、どの枠の制御点まで通ったかを覚えたか(レールに乗った直後は、乗った位置より手前の制御点を通ったものとして覚えるだけにする)
	bool isFrameChoicePointKnown_ = false;

	// プレイヤーの体力を、画面の縁から迫る敵のインク(ポストプロセス)で表現する
	std::unique_ptr<DamageInkEffect> damageInkEffect_;

	// H キーで開く操作説明(操作方法と画面の流れ)
	std::unique_ptr<HelpOverlay> helpOverlay_;

	// 前フレームがPlayモードだったか(Playに入った瞬間を検出してリセットするのに使う)
	bool wasPlayMode_ = false;

	// マウスカーソルの表示状態(Playモード中にTABキーで切り替え。Editモードでは常に表示する)
	bool isCursorVisible_ = true;
	// マウスカーソルをウィンドウ内に閉じ込めているか(カーソルを隠している間だけ閉じ込め、ウィンドウ外の誤クリックを防ぐ)
	bool isCursorClipped_ = false;

	// Playに入ったときにタイトル・スタート演出を飛ばし、レールの上からすぐプレイを始めるか(デバッグ用。ImGuiのチェックボックスで切り替える)
	bool skipTitle_ = false;
	// Playに入ったときに、Rail Editorで選んでいた制御点からプレイを始めるか(デバッグ用。ImGuiのチェックボックスで切り替える)
	bool startsFromSelectedPoint_ = false;
	// Playに入ったときにRail Editorで編集していたレールと制御点(途中から始める位置と、Editへ戻ったときに選択を戻すのに使う)
	int editRailIndex_ = 0;
	int editPointIndex_ = -1;
	// 今回のPlayを選んだ制御点から始めているか(落下リスタートでも同じ位置から始め直すのに使う)
	bool isPlayingFromPoint_ = false;
	// 次の弾を撃てるようになるまでの残り時間(秒。押しっぱなしの連射の間隔に使う)
	float fireCooldown_ = 0.0f;
	// 残機(落下・体力切れで1つ減り、0になったらゲームオーバー。やり直しの ResetPlayState() では戻さない)
	int lives_ = kMaxLives;
	// 残機が尽きて、やられ演出の最中か(自機を消し、操作・判定を止め、周りをスローにする)
	bool isDefeated_ = false;
	// やられ演出が始まってからの経過時間(秒)
	float defeatTimer_ = 0.0f;
	// 大ジャンプでスタート台に着地したか、ボスを倒して、クリア画面へ移るのを待っている最中か(操作・判定を止める)
	bool isStageCleared_ = false;
	// クリア画面への切り替えを始めるまでの時間(秒。着地したときとボスを倒したときで変える)
	float stageClearDuration_ = kStageClearDuration;
	// スタート台に着地してからの経過時間(秒)
	float stageClearTimer_ = 0.0f;

	// 最後に通ったチェックポイント(レールから落ちたら、ここからやり直す)
	struct Checkpoint{
		int railIndex = -1;                  // チェックポイントの制御点があるレール(-1: まだ通っていない)
		int pointIndex = -1;                 // チェックポイントの制御点
		std::vector<bool> targetAliveStates; // 通った時点での的ごとの生存状態
	};
	Checkpoint checkpoint_;

	// レールごとに、鍵の的が残っていて出ていないか(毎フレーム求め直す。配列を作り直さないようメンバーに持つ)
	std::vector<bool> lockedRails_;

	// 1フレームの経過時間(エンジンが固定60fps前提(TimeManagerで60fps固定)なので、そのまま合わせる)
	static constexpr float kDeltaTime = 1.0f / 60.0f;
	// Playを始めたとき・コンティニューしたときの残機
	static constexpr int kMaxLives = 3;
	// 復活したときに、透明な体が元に戻りきるまでの時間(秒)
	static constexpr float kRespawnRevealDuration = 0.8f;
	// やられ演出で、自機が弾けてからゲームオーバー画面への切り替えを始めるまでの時間(秒)
	static constexpr float kDefeatDuration = 1.4f;
	// やられ演出の間の、周り(敵・インクの演出)の時間の進み方(通常の何倍か)
	static constexpr float kDefeatTimeScale = 0.35f;
	// 鍵の的の目印・案内を出す、プレイヤーから鍵の的までの距離
	static constexpr float kKeyTargetGuideDistance = 35.0f;
	// ゴールの的が現れたときに出す「撃ちまくれ!!!」の画像(tools/generate_stage_clear_assets.py で生成する)と、出す高さ(画面の上からの割合)
	inline static const std::string kGoalBannerTexturePath = "resource/UI/goalBanner.png";
	static constexpr float kGoalBannerHeightRate = 0.2f;
	// ボスが2形態目に変わったときに出す「まだ終わらない!!」と、輪を塗り返す予告のときに出す飛び移り方の案内の画像(tools/generate_boss_ui_assets.py で生成する)
	inline static const std::string kBossPhaseBannerTexturePath = "resource/UI/bossPhaseBanner.png";
	inline static const std::string kBossRingHintTexturePath = "resource/UI/bossRingHint.png";
	// 飛び移り方の案内を出す高さ(画面の上からの割合。ボスに重ならないよう画面の上の方に出す)
	static constexpr float kBossRingHintHeightRate = 0.2f;
	// ボスが2形態目に変わった直後の、ゲームの進む速さ(通常の何倍か)と、ゆっくりにしておく時間(秒。実際の時間)
	static constexpr float kBossPhaseChangeTimeScale = 0.3f;
	static constexpr float kBossPhaseChangeSlowDuration = 1.0f;
	// 最初に飛び移り方の案内を出したときの、ゲームの進む速さ(通常の何倍か)と、ゆっくりにしておく最大の時間(秒。実際の時間)
	// 飛び移るか、飛び移れなくなったら、最大の時間より前でも元に戻す
	static constexpr float kRailSwitchSlowTimeScale = 0.25f;
	static constexpr float kRailSwitchSlowMaxDuration = 3.0f;
	// ゲームの進む速さを、ゆっくりにする・戻すときの変わる速さ(大きいほどすぐ切り替わる)
	static constexpr float kRailSwitchSlowSharpness = 12.0f;
	// 自機が弾けた瞬間の衝撃(動きを止める時間、画面の揺れの幅・収まるまでの時間)
	static constexpr float kDefeatHitStopDuration = 0.15f;
	static constexpr float kDefeatShakeAmplitude = 0.25f;
	static constexpr float kDefeatShakeDuration = 0.6f;
	// 自機が弾けた瞬間に、自機を中心にかける放射ブラーの強さと消えるまでの時間
	static constexpr float kDefeatRadialBlurWidth = 0.03f;
	static constexpr float kDefeatRadialBlurDuration = 0.5f;
	// ゴールの的を壊した瞬間の衝撃(動きを止める時間、画面の揺れの幅・収まるまでの時間)
	// ステージクリアの瞬間なので、出発ゲートが開く瞬間・やられ演出より強くする
	static constexpr float kGoalBreakHitStopDuration = 0.2f;
	static constexpr float kGoalBreakShakeAmplitude = 0.35f;
	static constexpr float kGoalBreakShakeDuration = 0.7f;
	// ゴールの的を壊した瞬間に、的を中心にかける放射ブラーの強さと消えるまでの時間
	static constexpr float kGoalBreakRadialBlurWidth = 0.04f;
	static constexpr float kGoalBreakRadialBlurDuration = 0.6f;
	// ゴールの的を壊してから大ジャンプで跳ぶまでの間の、破片・しぶきの時間の進み方(通常の何倍か)
	static constexpr float kGoalBreakTimeScale = 0.3f;
	// 雑魚敵を倒した瞬間の衝撃(動きを止める時間、画面の揺れの幅・収まるまでの時間)
	// 何体も続けて倒すため、枠を選んだ瞬間より弱く短くし、手応えだけを足す
	static constexpr float kEnemyDefeatHitStopDuration = 0.05f;
	static constexpr float kEnemyDefeatShakeAmplitude = 0.08f;
	static constexpr float kEnemyDefeatShakeDuration = 0.2f;
	// プレイヤーが弾を受けた瞬間の衝撃(画面の揺れの幅・収まるまでの時間)
	// 避けたり撃ち返したりする最中なので、演出の時間は止めず、画面だけを小さく揺らす(画面の縁の赤い光は DamageInkEffect が出す)
	static constexpr float kPlayerHitHitStopDuration = 0.0f;
	static constexpr float kPlayerHitShakeAmplitude = 0.1f;
	static constexpr float kPlayerHitShakeDuration = 0.25f;
	// 射撃に使うマウスボタン(左ボタン)
	static constexpr int kShootMouseButton = 0;
	// 押しっぱなしで連射するときの弾の発射間隔(秒)
	static constexpr float kFireInterval = 0.1f;
	// 残り時間がこれ以下なら撃てるとみなす(小数の誤差で残り時間がわずかに残り、発射が1フレーム遅れないよう半フレーム分の余裕を持たせる)
	static constexpr float kFireIntervalTolerance = kDeltaTime * 0.5f;
	// 弾を撃ったときに手元から飛び散らせるインクのしぶきの数
	static constexpr int kMuzzleSplashCount = 3;
	// 枠を撃って選んだ瞬間の衝撃(動きを止める時間、画面の揺れの幅・収まるまでの時間)と、枠から飛び散らせるインクのしぶきの数
	static constexpr float kFrameChosenHitStopDuration = 0.08f;
	static constexpr float kFrameChosenShakeAmplitude = 0.1f;
	static constexpr float kFrameChosenShakeDuration = 0.3f;
	static constexpr int kFrameChosenSplashCount = 12;
	// 枠を撃って選んだ瞬間に、枠を中心にかける放射ブラーの強さと消えるまでの時間
	static constexpr float kFrameChosenRadialBlurWidth = 0.02f;
	static constexpr float kFrameChosenRadialBlurDuration = 0.3f;
	// 枠を立てるレールの先の位置を求めるときに、1回に進める距離(曲がっているレールでも先の位置がずれない程度に短くする)
	static constexpr float kFrameAnchorStepDistance = 1.0f;
	// レールに乗り込んで出発した瞬間に、足元から飛び散らせるインクのしぶきの数
	static constexpr int kLaunchSplashCount = 10;
	// レールに乗り込んで出発した瞬間に、足元に残すインクの跡の半径と、高く飛び散らせて台に落とすしぶきの数
	static constexpr float kLaunchInkRadius = 1.1f;
	static constexpr int kLaunchBurstCount = 24;
	// 弾がスタート台に当たったときに跳ねさせるインクのしぶきの数
	static constexpr int kBulletLandSplashCount = 4;
	// 出発ゲートの遮断棒が跳ね上がった瞬間に、ゲートから飛び散らせるインクのしぶきの数
	static constexpr int kGateBurstCount = 20;
	// 遮断棒が跳ね上がった瞬間の衝撃(ゲートとインクの動きを止める時間、画面の揺れの幅・収まるまでの時間)
	static constexpr float kGateHitStopDuration = 0.1f;
	static constexpr float kGateShakeAmplitude = 0.12f;
	static constexpr float kGateShakeDuration = 0.4f;
	// 遮断棒が跳ね上がった瞬間に、ゲートを中心にかける放射ブラーの強さと消えるまでの時間
	static constexpr float kGateRadialBlurWidth = 0.02f;
	static constexpr float kGateRadialBlurDuration = 0.35f;
	// 大ジャンプでスタート台に着地した瞬間の衝撃(動きを止める時間、画面の揺れの幅・収まるまでの時間)
	static constexpr float kReturnLandHitStopDuration = 0.1f;
	static constexpr float kReturnLandShakeAmplitude = 0.25f;
	static constexpr float kReturnLandShakeDuration = 0.5f;
	// 大ジャンプでスタート台に着地した瞬間に、着地点を中心にかける放射ブラーの強さと消えるまでの時間
	static constexpr float kReturnLandRadialBlurWidth = 0.025f;
	static constexpr float kReturnLandRadialBlurDuration = 0.4f;
	// 大ジャンプでスタート台に着地してから、クリア画面への切り替えを始めるまでの時間(秒)
	// 着地の揺れ(kReturnLandShakeDuration)が収まり、インクのしぶきが落ちきるのを見せてから移る
	static constexpr float kStageClearDuration = 1.0f;
	// ボスを倒してから、クリア画面への切り替えを始めるまでの時間(秒)
	// 体が弾けて「STAGE CLEAR!」が出て、飛び散った破片がゆっくり広がっていくのを見せてから移る
	static constexpr float kBossDefeatClearDuration = 3.4f;
	// ボスを倒してから、体が大きく弾けて消えるまでの時間(秒)と、その間に小さな破片を出す間隔(秒)
	static constexpr float kBossDefeatVanishTime = 1.2f;
	static constexpr float kBossDefeatBurstInterval = 0.15f;
	// 小さな破片を出す位置を、出すたびに体の周りで回す角度(ラジアン。黄金角にして、同じ場所に続けて出ないようにする)
	static constexpr float kBossDefeatBurstAngleStep = 2.39996f;
	// 小さな破片を出す位置の高さを、出すたびに上下へ振る速さ(回す角度に対する割合)
	static constexpr float kBossDefeatBurstHeightRate = 0.37f;
	// ボスを倒した瞬間の衝撃(動きを止める時間、画面の揺れの幅・収まるまでの時間。体が弾ける瞬間より小さくする)
	static constexpr float kBossDefeatHitStopDuration = 0.12f;
	static constexpr float kBossDefeatShakeAmplitude = 0.15f;
	static constexpr float kBossDefeatShakeDuration = 1.2f;
	// 通路の壁が壊れた瞬間に、壁から高く飛び散らせて台に落とすインクのしぶきの数
	static constexpr int kBarrierBurstCount = 20;
	// 通路の壁が壊れた瞬間の衝撃(動きを止める時間、画面の揺れの幅・収まるまでの時間。出発ゲートが開く瞬間と同じくらいにする)
	static constexpr float kBarrierBreakHitStopDuration = 0.1f;
	static constexpr float kBarrierBreakShakeAmplitude = 0.15f;
	static constexpr float kBarrierBreakShakeDuration = 0.4f;
};
