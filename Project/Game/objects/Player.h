#pragma once

#include "MyMath.h"
#include "Model.h"
#include "RailEditor.h"
#include <memory>
#include <string>

// 前方宣言
namespace Engine{
	class Input;
	class Obj3D;
	class Obj3dCommon;
}
class StartPlatform;
class InkEffectManager;

/// <summary>
/// プレイヤー
/// スタート台の上から始まり、台の上をWASDで自由に動いて、台と重なったレールの始点へ歩いて乗る(出発ゲートが閉じている間はゲートより先へ進めない)。
/// レールに沿って自動で進み、レール上ではWASDで自由に動けない(射撃に専念させる)。
/// レール上でジャンプするとレールに沿って進みながらその場で跳ね、A/Dを押しながらジャンプすると並走しているレールへ飛び移る(跳ねている途中でも飛び移れる)。
/// 跳ねている・飛び移っている途中に押したジャンプは、着地の直前に押したものだけ覚えておき、着地したフレームに受け付ける(先行入力)。
/// スタート台から落下中にレールの真上でレールの高さを跨ぐと、そのレールに乗る。
/// 体力を持ち、敵弾が当たると減る(被弾後は一定時間無敵)。
///
/// レール走行・レール上で跳ねる・並走レールへ飛び移る・スタート台の上を歩く・ジャンプ/落下の各状態は、
/// State を継承した状態クラス(PlayerState.h)に分けてある。このクラスは今の状態を1つだけ持ち、移動の処理を今の状態に任せる。
/// </summary>
class Player{
public:
	Player();
	~Player();

	/// <summary>
	/// 初期化処理(モデルの生成と、調整項目のGlobalVariablesへの登録)
	/// </summary>
	/// <param name="objCommon">3Dオブジェクト共通設定</param>
	/// <param name="paramGroup">調整項目を登録するGlobalVariablesのグループ名</param>
	void Initialize(Engine::Obj3dCommon* objCommon,const std::string& paramGroup);

	// 被弾したときの火花を出す演出を設定する(設定しなければ火花を出さない)
	void SetInkEffect(InkEffectManager* inkEffect){ inkEffect_ = inkEffect; }

	// レール先頭・オンレール・体力満タンの初期状態に戻す
	void Reset();

	/// <summary>
	/// スタート台の上に立たせ、オフレールの状態から始める(Reset()の後に呼ぶ)
	/// </summary>
	/// <param name="startPosition">立たせる位置(台の上面)</param>
	/// <param name="startRotation">カメラ・プレイヤーの基準向き(レールの始点の向きにそろえる)</param>
	void StartOnPlatform(const Engine::Vector3& startPosition,const Engine::Vector3& startRotation);

	// スタート台の上にいる間の基準向きを付け替える(選んだゲートのステージのレールの始点の向きにそろえるときに使う)
	void SetPlatformBaseRotation(const Engine::Vector3& rotation){ freeBaseRotation_ = rotation; }

	// レールの進行度startTの位置にオンレールの状態で乗せる(出発の演出でレールへ乗せるときに使う。体力はそのまま)
	// 始点以外を指定すると、Editモードで選んだ制御点から途中のプレイを始められる
	void BoardRailStart(float startT = 0.0f);

	/// <summary>
	/// 出発の演出中に、プレイヤーの表示を演出側で決めた位置・向き・大きさにする(UpdateTransform() の後に呼んで上書きする)
	/// </summary>
	/// <param name="position">表示する位置(足元)</param>
	/// <param name="rotate">モデルの向き</param>
	/// <param name="scaleRate">通常の大きさに掛ける倍率(軸ごと)</param>
	void SetDirectedPose(const Engine::Vector3& position,const Engine::Vector3& rotate,const Engine::Vector3& scaleRate);

	/// <summary>
	/// レールを進む速さを一時的に上げ、時間とともに元の速さへ戻す(発射台から飛び出した直後に使う)
	/// </summary>
	/// <param name="rate">かけ始めの速さの倍率</param>
	/// <param name="duration">元の速さへ戻りきるまでの時間(秒)</param>
	void StartRailBoost(float rate,float duration);

	/// <summary>
	/// レールの進行(プレイ可能かつオンレール中、かつ終端未到達のときだけ進める)
	/// </summary>
	/// <param name="railEditor">進行するレール</param>
	/// <param name="isGameplayActive">プレイ可能かどうか</param>
	/// <param name="deltaTime">経過時間(秒)</param>
	void UpdateRailProgress(RailEditor* railEditor,bool isGameplayActive,float deltaTime);

	// オンレール/オフレールの状態に応じて、カメラ・プレイヤーの基準位置と基準向きを求める
	void UpdateBasePose(const RailEditor* railEditor);

	/// <summary>
	/// 表示位置の計算とモデルの行列更新(着地・跳び上がりでの体のつぶれ・伸びもここで進める)
	/// </summary>
	/// <param name="cameraRotation">カメラの向き(体を照準の方向へ向けるために使う)</param>
	/// <param name="hopHeight">タイトル中の跳ねの高さ(見た目だけに反映する)</param>
	/// <param name="deltaTime">経過時間(秒。体のつぶれ・伸びを元の形へ戻すのに使う)</param>
	void UpdateTransform(const Engine::Vector3& cameraRotation,float hopHeight,float deltaTime);

	// 被弾後の無敵時間を進める
	void UpdateInvincible(float deltaTime);
	// 体力の自然回復を進める(最後に被弾してから決めた時間がたつと、体力が時間とともに少しずつ戻る)
	void UpdateRegeneration(float deltaTime);
	// レールを進む速さに掛ける倍率を設定する(ボスの2形態目で輪を回る速さを上げるのに使う。1で元の速さ)
	void SetRailSpeedRate(float rate){ railSpeedRate_ = rate; }

	/// <summary>
	/// 透明な体がだんだん元に戻る、現れる演出を始める(復活したとき用。Reset() で止まる)
	/// </summary>
	/// <param name="style">見せ方(横じまが太くなって埋まる / 光る境界線が下から上へ通る)</param>
	/// <param name="duration">元に戻りきるまでの時間(秒)</param>
	void StartReveal(Engine::Model::RevealStyle style,float duration);

	// 現れる演出を進める
	void UpdateReveal(float deltaTime);

	/// <summary>
	/// 敵弾が当たったときの処理(無敵中でなければ体力を減らし、無敵時間を始める)
	/// </summary>
	/// <param name="damage">減らす体力の量</param>
	/// <returns>体力を減らしたときtrue(無敵中・体力が尽きているときはfalse。画面を揺らすのに使う)</returns>
	bool TakeDamage(float damage);
	/// <summary>
	/// 敵のインクに浸かっている間などの、時間に応じて減り続けるダメージを受ける(無敵中でも減り、無敵時間は始めない)
	/// </summary>
	/// <param name="damagePerSecond">1秒あたりに減らす体力の量</param>
	/// <param name="deltaTime">経過時間(秒)</param>
	void TakeContinuousDamage(float damagePerSecond,float deltaTime);

	/// <summary>
	/// ジャンプ・WASD移動・着地判定(レール上ではWASD移動はせず、その場でのジャンプと並走レールへの乗り換えのみ)
	/// </summary>
	/// <param name="input">入力</param>
	/// <param name="railEditor">着地先を探すレール</param>
	/// <param name="startPlatform">上に立てるスタート台(出発ゲートが閉じている間はゲートより先へ進めない)</param>
	/// <param name="cameraForward">カメラの前方ベクトル(WASD移動の基準)</param>
	/// <param name="cameraRight">カメラの右方向ベクトル(WASD移動の基準)</param>
	/// <param name="groundHeight">地面の高さ(ここまで落ちたらリスタートが必要)</param>
	/// <param name="deltaTime">経過時間(秒)</param>
	/// <returns>どのレールにも乗れずに地面まで落ち、リスタートが必要になったときtrue</returns>
	bool UpdateMovement(Engine::Input* input,RailEditor* railEditor,const StartPlatform* startPlatform,const Engine::Vector3& cameraForward,const Engine::Vector3& cameraRight,float groundHeight,float deltaTime);

	// 描画処理
	void Draw();

	// 当たり判定用に、モデルから求めたワールド座標系の境界球を取得
	Engine::Model::BoundingSphere GetHitSphere() const;

	// 表示位置を取得(敵の検知・開始演出の基準に使う。タイトル中の跳ねは含まない)
	const Engine::Vector3& GetPosition() const{ return position_; }
	// カメラ・プレイヤーの共通の基準位置を取得
	const Engine::Vector3& GetBasePosition() const{ return basePosition_; }
	// カメラ・プレイヤーの共通の基準向きを取得
	const Engine::Vector3& GetBaseRotation() const{ return baseRotation_; }
	// 弾を撃ち出す位置を取得(足元から構えた手元の高さまで上げた位置)
	Engine::Vector3 GetMuzzlePosition() const{ return {position_.x, position_.y + kMuzzleHeight, position_.z}; }

	// ゴールのレールの終点に着いて止まったかどうか(オンレール中に終端まで進んだらtrue。ゴール以外のレールは終点でレールから外れるためtrueにならない)
	bool HasReachedGoal() const;
	// 体力が尽きたかどうか
	bool IsDead() const{ return hp_ <= 0.0f; }

	// デバッグ表示用の取得
	float GetRailT() const{ return railT_; }
	// オンレール中かどうか(今の移動の状態が答える)
	bool IsOnRail() const;
	// 足がレールに着いているかどうか(オンレール中で、跳ねている途中でも並走レールへ飛び移っている途中でもないときtrue)
	bool IsGroundedOnRail() const;
	// 並走レールへ飛び移れる状態かどうか(足がレールに着いているときと、レールの上で跳ねている途中に true。飛び移っている途中は false)
	bool CanSwitchRail() const;

	/// <summary>
	/// 今のレールから飛び移れる並走レールが、左右どちらにあるかを求める(A/D+SPACE の案内を出すのに使う)
	/// 飛び移るとき(TrySwitchToSideRail)と同じく、近さ・高さの差・真横にあるかで判定する
	/// </summary>
	/// <param name="railEditor">探すレール</param>
	/// <param name="cameraRight">カメラの右方向(A/D で飛び移る向きの基準)</param>
	/// <param name="outRailIndex">飛び移れるレールのインデックス(無いときは -1)</param>
	/// <returns>右(D)にあれば 1、左(A)にあれば -1、無ければ 0</returns>
	int FindSideRailDirection(const RailEditor* railEditor,const Engine::Vector3& cameraRight,int& outRailIndex) const;
	float GetFreeVelocityY() const{ return freeVelocityY_; }
	float GetHp() const{ return hp_; }
	float GetMaxHp() const{ return maxHp_; }
	// 体力の残りの割合(0: 尽きた 〜 1: 満タン)を取得(体力の表現に使う)
	float GetHpRate() const{ return (maxHp_ > 0.0f)?hp_ / maxHp_:0.0f; }
	float GetInvincibleTimer() const{ return invincibleTimer_; }

	// 足の裏の左右の幅の半分(モデルの足の裏の幅0.5の半分0.25に、表示スケール0.3を掛けた値)
	static constexpr float kFootHalfWidth = 0.075f;
	// 着地判定で使う水平方向(XZ平面)の許容距離
	// 見た目どおりに、足の裏が管に少しでも掛かっていれば乗れるよう、管の半径と足の裏の幅の半分を足した距離にする
	// レールエディターで着地できる範囲を可視化するのにも使う
	static constexpr float kOnRailHorizontalThreshold = RailEditor::kTubeRadius + kFootHalfWidth;

private:
	// 移動の状態の基底クラスと、状態ごとのクラス(定義は PlayerState.h)
	// このクラスの中で宣言し、各状態からプレイヤーの位置・速度・レールの進行度を直接動かせるようにする
	class State;
	class RailRunState;
	class RailAirborneState;
	class RailHopState;
	class RailSwitchState;
	class OffRailState;
	class PlatformState;
	class FallState;

	// 移動の状態に渡す、1フレーム分の入力と周りの情報
	struct MoveContext{
		Engine::Input* input = nullptr;                      // 入力
		RailEditor* railEditor = nullptr;            // 着地先・乗り換え先を探すレール
		const StartPlatform* startPlatform = nullptr; // 上に立てるスタート台
		Engine::Vector3 cameraForward = {0.0f, 0.0f, 0.0f};  // カメラの前方ベクトル(WASD移動の基準)
		Engine::Vector3 cameraRight = {0.0f, 0.0f, 0.0f};    // カメラの右方向ベクトル(WASD移動・飛び移る向きの基準)
		float deltaTime = 0.0f;                      // 経過時間(秒)
	};

	/// <summary>
	/// 移動の状態を切り替える
	/// </summary>
	/// <param name="nextState">切り替え先の状態(nullptr のときは切り替えない)</param>
	void ChangeState(std::unique_ptr<State> nextState);

	/// <summary>
	/// 今のレール以外で最も近いレールが、飛び移れる近さと高さにあるかを調べる(向きは調べない)
	/// </summary>
	/// <param name="railEditor">探すレール</param>
	/// <param name="outNearest">最も近いレール</param>
	/// <param name="outToRailXZ">水平方向(XZ平面)で見た、そのレールの最近傍点までの向きと距離(正規化していない)</param>
	/// <returns>飛び移れる近さと高さにあれば true</returns>
	bool FindSideRailInReach(const RailEditor* railEditor,RailEditor::NearestRailResult& outNearest,Engine::Vector3& outToRailXZ) const;

	// 描画用の3Dオブジェクト(三人称視点用のプレイヤーのモデル)
	std::unique_ptr<Engine::Obj3D> obj_;
	// 被弾したときの火花を出す演出(GameScene が持つものを借りる)
	InkEffectManager* inkEffect_ = nullptr;

	// 調整項目を登録したGlobalVariablesのグループ名
	std::string paramGroup_;

	// レール移動の進行度(0〜1)
	float railT_ = 0.0f;
	// レール終端(railT_=1.0)に到達したかどうか(到達後はループせず停止させる)
	bool isRailFinished_ = false;
	// 終点に着いてレールから外れたレールのインデックス(-1: なし)。落ちている間はこのレールに着地させない
	int endedRailIndex_ = -1;

	// 今の移動の状態(レール走行・跳ねる・飛び移る・台の上を歩く・ジャンプ/落下)
	// 跳ねている高さ・飛び移りの経過時間など、その状態の間だけ使う値は状態クラスが持つ
	std::unique_ptr<State> state_;
	// このフレームにレール・スタート台へ着地し、まだ着地のしぶきを出していないか
	// (着地は移動の状態が決め、しぶきは足元の位置が決まる UpdateTransform() で出す)
	bool isLandingPending_ = false;
	// このフレームに跳び上がり(跳ねる・飛び移る・ジャンプ)、まだ体を伸ばし始めていないか
	// (跳び上がりは移動の状態が決め、体の伸びは着地のつぶれと同じく UpdateTransform() で始める)
	bool isTakeoffPending_ = false;

	// プレイヤーの自立(ジャンプ+WASD移動)用の状態
	// オフレール中の基準座標(オンレール中のレール上の座標に相当する、カメラ・プレイヤーの共通の基準点)
	Engine::Vector3 freePosition_ = {0.0f, 0.0f, 0.0f};
	// オフレール中のY方向の速度(ジャンプ初速・重力の適用に使用)
	float freeVelocityY_ = 0.0f;
	// オフレール中の水平方向(XZ平面)の速度(レールの終点から飛び出した勢い。着地・リスタートで0に戻す)
	Engine::Vector3 freeVelocityXZ_ = {0.0f, 0.0f, 0.0f};
	// オフレール中の基準向き(レールを離れた瞬間の向きを固定して保持する)
	Engine::Vector3 freeBaseRotation_ = {0.0f, 0.0f, 0.0f};

	// カメラ・プレイヤーの共通の基準位置と基準向き(UpdateBasePose()で求める)
	Engine::Vector3 basePosition_ = {0.0f, 0.0f, 0.0f};
	Engine::Vector3 baseRotation_ = {0.0f, 0.0f, 0.0f};
	// 表示位置(UpdateTransform()で求める)
	Engine::Vector3 position_ = {0.0f, 0.0f, 0.0f};

	// 現在の体力(0になるとそれ以上減らない)	
	float hp_ = kDefaultMaxHp;
	// 体力の最大値(Reset()で調整項目から読み直す)
	float maxHp_ = kDefaultMaxHp;
	// 被弾後の無敵時間の残り(秒)。0より大きい間は敵弾が当たっても体力が減らない
	float invincibleTimer_ = 0.0f;
	// 最後にダメージを受けてからの経過時間(秒。決めた時間を超えると自然回復が始まる)
	float regenTimer_ = 0.0f;
	// レールを進む速さに掛ける倍率(SetRailSpeedRate()で受け取る)
	float railSpeedRate_ = 1.0f;

	// 現れる演出の見せ方(None のときは演出をしていない)・経過時間・元に戻りきるまでの時間(秒)
	Engine::Model::RevealStyle revealStyle_ = Engine::Model::RevealStyle::None;
	float revealTimer_ = 0.0f;
	float revealDuration_ = 0.0f;

	// 体のつぶれ・伸びの強さ(正: 縦につぶれる、負: 縦に伸びる。0のときは変形しない)と、つぶれ・伸び始めてからの経過時間(秒)
	float squashAmount_ = 0.0f;
	float squashTimer_ = 0.0f;

	// レールを進む速さを一時的に上げる倍率(かけ始め)と、元の速さへ戻りきるまでの時間・経過時間(秒)
	float railBoostRate_ = 1.0f;
	float railBoostDuration_ = 0.0f;
	float railBoostTimer_ = 0.0f;

	// レール全体の進行速度の初期値(1秒あたりに進むワールド座標の距離。保存済みJSONがあればそちらが優先される)
	static constexpr float kDefaultRailSpeed = 6.0f;
	// レール上で跳ねている間・並走レールへ飛び移っている間に、レールに沿って進む速さに掛ける割合(0で空中では前へ進まない)
	static constexpr float kRailAirborneSpeedRate = 0.3f;
	// モデルの表示スケール
	static constexpr float kScale = 0.3f;
	// 弾を撃ち出す高さ(足元からの高さ。モデルの身長1.66にkScaleを掛けた約0.5のうち、胸の高さにする)
	static constexpr float kMuzzleHeight = 0.35f;
	// 体力の最大値の初期値(保存済みJSONがあればそちらが優先される)
	static constexpr float kDefaultMaxHp = 100.0f;
	// 体力の最大値として設定できる下限(0以下にすると始めた瞬間にやられてしまうため)
	static constexpr float kMinMaxHp = 1.0f;
	// 被弾してから次に被弾できるようになるまでの無敵時間(秒)
	static constexpr float kInvincibleTime = 1.0f;
	// 最後にダメージを受けてから体力が戻り始めるまでの時間(秒)と、戻る速さ(1秒あたりの体力)の初期値(保存済みJSONがあればそちらが優先される)
	static constexpr float kDefaultHpRegenStartDelay = 3.0f;
	static constexpr float kDefaultHpRegenSpeed = 12.0f;
	// ジャンプ初速(上方向、1秒あたりの速度)
	// 最高到達点は 初速^2 / (2 * 重力) で約1.28m。スタート台のゲートの柱(1.4m)を超えない高さにしている
	static constexpr float kJumpSpeed = 5.0f;
	// 重力加速度(1秒あたりの下方向への速度変化量)
	static constexpr float kGravity = 9.8f;
	// オフレール中のWASD移動速度(1秒あたりの移動量)
	static constexpr float kMoveSpeed = 5.0f;
	// レールの終端の進行度
	static constexpr float kRailEndT = 1.0f;
	// ゴール以外のレールの終点から飛び出すときに、レールを進んでいた速さに掛ける割合(1で同じ速さのまま飛び出す)
	static constexpr float kRailEndLaunchSpeedRate = 0.4f;
	// ゴール以外のレールの終点から飛び出すときの、上向きの初速(通常のジャンプより小さくして飛びすぎないようにする)
	static constexpr float kRailEndJumpSpeed = 2.5f;
	// 並走レールへの乗り換えができる水平方向(XZ平面)の最大距離
	static constexpr float kSideRailSwitchMaxDistance = 8.0f;
	// 並走レールへの乗り換えができる高さの差の最大値
	static constexpr float kSideRailSwitchMaxHeightDiff = 3.0f;
	// 並走レールが押した方向の真横にあるとみなす、方向ベクトルとの内積の下限(1に近いほど真横に限定される)
	static constexpr float kSideRailDirectionThreshold = 0.7f;
	// 並走レールへ飛び移るのにかける時間(秒)
	static constexpr float kRailSwitchDuration = 0.4f;
	// 並走レールへ飛び移るときの山なりの最も高い位置の高さ
	static constexpr float kRailSwitchArcHeight = 1.0f;
	// 進行度0〜1の放物線 s*(1-s) の頂点(s=0.5で0.25)を1にそろえるための係数
	static constexpr float kParabolaPeakScale = 4.0f;
	// スタート台の上からレールへ歩いて乗れる、レールとの高さの差の最大値
	static constexpr float kPlatformBoardHeightRange = 0.5f;
	// レールの上で跳ねている・飛び移っている間に押した SPACE を覚えておく時間(秒)
	// 着地の直前に押したものだけを着地したフレームに受け付け、早く押しすぎたものは捨てて思っていないジャンプにならないようにする
	static constexpr float kJumpBufferTime = 0.15f;
	// 並走レールへ飛び移っている途中に、飛ぶ方向へ体を傾ける最大の角度(ラジアン。約20度)
	static constexpr float kRailSwitchLeanAngle = 0.35f;
	// 飛び移るときに体を傾ける、水平方向に動く距離の下限(これより横へ動かない飛び移りは、傾ける向きが決まらないため傾けない)
	static constexpr float kMinLeanOffset = 0.1f;
	// 着地したときに体が縦につぶれる割合(0.25で、高さが一瞬 75% になる)
	static constexpr float kLandingSquashAmount = 0.25f;
	// 跳び上がったときに体が縦に伸びる割合(0.2で、高さが一瞬 120% になる)
	static constexpr float kTakeoffStretchAmount = 0.2f;
	// つぶれ・伸びから元の形へ戻るまでの時間(秒)
	static constexpr float kSquashStretchDuration = 0.25f;
	// 縦に縮んだ(伸びた)割合に対して、横へ広げる(細くする)割合(半分にすると、体のかさがおおよそ変わらない)
	static constexpr float kSquashWidthRate = 0.5f;
};
