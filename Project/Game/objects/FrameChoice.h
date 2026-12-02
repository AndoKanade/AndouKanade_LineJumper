#pragma once

#include "MyMath.h"
#include "objects/FrameKind.h"
#include <array>
#include <memory>

// 前方宣言
class Sprite;
class SpriteCommon;
class PlayerBulletManager;

/// <summary>
/// 戦いの途中で目の前に出す「枠」の選択と、選んだ枠の力
/// 枠を出す制御点を通ると、プレイヤーの前方に左右2つの枠が近づいてくる(その間はゲームをゆっくりにする)。
/// 弾を当てた枠が画面いっぱいに広がって画面の縁になり、画面全体がその枠の色に色づく。選んだ枠の力はプレイヤーに、選ばなかった枠の力は敵に付く。
/// 縁は時間とともに端から消えていき、消えきると力も消える。どちらも撃たないまま枠が近づききったら、出した枠の力はすべて敵に付く。
/// 枠は3D空間の位置を画面上へ写したスプライトで描く(ImGui を使わないため、Release 構成でも表示される)。
/// </summary>
class FrameChoice{
public:
	FrameChoice();
	~FrameChoice();

	/// <summary>
	/// 初期化処理(テクスチャの読み込み・スプライトの生成と、調整項目の登録)
	/// </summary>
	/// <param name="spriteCommon">スプライト共通部</param>
	/// <param name="paramGroup">調整項目を登録する GlobalVariables のグループ名</param>
	void Initialize(SpriteCommon* spriteCommon,const char* paramGroup);

	// 何も出ていない状態に戻し、プレイヤー・敵に付いている力も消す(やり直し・Edit へ戻ったとき用)
	void Reset();

	/// <summary>
	/// 枠を出し始める(前に付いていた力は、プレイヤー・敵ともここで消す)
	/// </summary>
	/// <param name="leftKind">左の枠の種類(FrameKind::kNone なら出さない)</param>
	/// <param name="rightKind">右の枠の種類(FrameKind::kNone なら出さない)</param>
	void Begin(int leftKind,int rightKind);

	/// <summary>
	/// 更新処理(枠の動き・弾との当たり判定・縁の残り時間を進める)
	/// </summary>
	/// <param name="deltaTime">経過時間(秒。ゆっくりにしていない、実際の時間)</param>
	/// <param name="basePosition">プレイヤーの基準位置(枠はここから前方に置く)</param>
	/// <param name="railForward">レールの進む向き(枠を置く前方の向き)</param>
	/// <param name="cameraPosition">カメラの位置(カメラの後ろにある枠は描かない)</param>
	/// <param name="cameraForward">カメラの前方ベクトル</param>
	/// <param name="viewProjection">カメラのビュー・プロジェクション行列(枠の画面上の位置を求める)</param>
	/// <param name="bullets">プレイヤーの弾(当たった枠を選ぶ)</param>
	void Update(float deltaTime,const Vector3& basePosition,const Vector3& railForward,const Vector3& cameraPosition,const Vector3& cameraForward,const Matrix4x4& viewProjection,PlayerBulletManager& bullets);

	// 描画処理(スプライト共通の描画前処理も含む。何も出ていないときは何もしない)
	void Draw();

	/// <summary>
	/// このフレームで枠が選ばれたかを取得し、選ばれていれば選ばれた枠の中心を返す(1回取得したら消える。選んだ瞬間の演出に使う)
	/// </summary>
	/// <param name="outPosition">選ばれた枠の中心(ワールド座標)</param>
	bool ConsumeChosen(Vector3& outPosition);

	// 枠が近づいてきている(選んでいる)最中か
	bool IsChoosing() const{ return state_ == State::Choosing; }
	// ゲームの進む速さ(通常の何倍か。枠を選んでいる間はゆっくりにする。カメラ・照準には掛けない)
	float GetWorldTimeScale() const{ return timeScale_; }

	// プレイヤーの与えるダメージの倍率(攻撃の枠)
	float GetPlayerDamageRate() const;
	// プレイヤーの受けるダメージの倍率(防御の枠)
	float GetPlayerDamageTakenRate() const;
	// プレイヤーの連射の間隔の倍率(速さの枠)
	float GetPlayerFireIntervalRate() const;
	// 敵の与えるダメージの倍率(攻撃の枠)
	float GetEnemyDamageRate() const;
	// 敵の受けるダメージの倍率(防御の枠)
	float GetEnemyDamageTakenRate() const;
	// 敵の時間の進む速さの倍率(速さの枠。動き・攻撃の間隔・弾の速さがまとめて速くなる)
	float GetEnemyTimeRate() const;

private:
	// 枠の選択の段階
	enum class State{
		Idle,      // 何も出ていない(付いている力が残っていることはある)
		Choosing,  // 枠が近づいてきている(撃って選ぶ)
		Expanding, // 選んだ枠が画面いっぱいへ広がっている
		Active,    // 選んだ枠が画面の縁になり、時間とともに消えていく
		Ending     // 縁と色づきが消えていく
	};

	// 1つの枠
	struct Frame{
		int kind = FrameKind::kNone; // 枠の種類(FrameKind::kNone なら出していない)
		float side = 0.0f;           // 置く横の位置(-1: 左、0: 真ん中、1: 右)
		Vector3 center = {0.0f, 0.0f, 0.0f}; // 3D空間の中心
		bool isOnScreen = false;     // 画面上の位置が求まったか(カメラの前にあるか)
		Vector2 screenMin = {0.0f, 0.0f}; // 画面上の左上(ピクセル)
		Vector2 screenMax = {0.0f, 0.0f}; // 画面上の右下(ピクセル)
	};

	// 1つの枠を描くスプライト(中の塗り・縁の4辺・名前)
	struct FrameSprites{
		std::unique_ptr<Sprite> fill;
		std::array<std::unique_ptr<Sprite>,4> edges;
		std::array<std::unique_ptr<Sprite>,FrameKind::Count> labels;
	};

	// 調整項目の値をまとめて読む
	struct Params{
		float choiceDuration;
		float choiceTimeScale;
		float timeScaleSharpness;
		float expandDuration;
		float activeDuration;
		float endDuration;
		float startDistance;
		float endDistance;
		float height;
		float sideOffset;
		float halfWidth;
		float halfHeight;
		float hitRadius;
		float tintAlpha;
		float borderThickness;
	};
	Params LoadParams() const;

	// 枠の3D空間の中心と、画面上の範囲を求め直す
	void UpdateFramePlacement(const Params& params,float distance,const Vector3& basePosition,const Vector3& railForward,const Vector3& cameraPosition,const Vector3& cameraForward,const Matrix4x4& viewProjection);
	// 指定した枠を選び、選ばなかった枠の力を敵に付ける
	void Choose(int frameIndex);
	// 枠を選ばないまま近づききったときに、出した枠の力をすべて敵に付ける
	void GiveAllToEnemy();
	// 付いている力をプレイヤー・敵とも消す
	void ClearPowers();

	/// <summary>
	/// 長方形の縁の4辺を描くスプライトを並べる(edgeLength で縁の残りの長さを決め、左上から時計回りに消していく)
	/// </summary>
	/// <param name="edges">縁の4辺のスプライト</param>
	/// <param name="screenMin">長方形の左上(ピクセル)</param>
	/// <param name="screenMax">長方形の右下(ピクセル)</param>
	/// <param name="thickness">縁の太さ(ピクセル)</param>
	/// <param name="remainingRate">縁の残りの割合(1: すべて残っている、0: 消えた)</param>
	/// <param name="color">縁の色</param>
	static void LayoutEdges(std::array<std::unique_ptr<Sprite>,4>& edges,const Vector2& screenMin,const Vector2& screenMax,float thickness,float remainingRate,const Vector4& color);
	// スプライトを左上と大きさで置き、色を付けて行列を更新する
	static void PlaceSprite(Sprite& sprite,const Vector2& leftTop,const Vector2& size,const Vector4& color);

	SpriteCommon* spriteCommon_ = nullptr;
	// 調整項目を登録した GlobalVariables のグループ名
	const char* paramGroup_ = nullptr;

	// 今の段階と、その段階に入ってからの経過時間(秒)
	State state_ = State::Idle;
	float stateTimer_ = 0.0f;
	// ゲームの進む速さ(目標の速さへ少しずつ近づける)
	float timeScale_ = 1.0f;

	// 左右の枠
	std::array<Frame,2> frames_;
	// 選ばれた枠の番号(-1: まだ選ばれていない)
	int chosenIndex_ = -1;
	// 選ばれた枠が広がり始めたときの画面上の範囲
	Vector2 expandStartMin_ = {0.0f, 0.0f};
	Vector2 expandStartMax_ = {0.0f, 0.0f};
	// このフレームで選ばれたか(選んだ瞬間の演出用。取得したら消す)
	bool isChosenPending_ = false;

	// プレイヤー・敵に付いている力(プレイヤーは1つ、敵は選ばれなかった枠すべて)
	int playerKind_ = FrameKind::kNone;
	std::array<bool,FrameKind::Count> enemyKinds_ = {};
	// 力が付いてからの経過時間(秒。縁の残り・力が消えるまでの時間に使う)
	float powerTimer_ = 0.0f;
	// 付いている力が残っているか
	bool hasPower_ = false;

	// 左右の枠のスプライト、画面の縁のスプライト、画面全体の色づけのスプライト
	std::array<FrameSprites,2> frameSprites_;
	std::array<std::unique_ptr<Sprite>,4> borderEdges_;
	std::unique_ptr<Sprite> tint_;
	// 今のフレームで描くものの濃さ(0なら描かない)
	float frameAlpha_ = 0.0f;
	float borderAlpha_ = 0.0f;
	float tintAlpha_ = 0.0f;
	// 縁の残りの割合と太さ(ピクセル)
	float borderRemainingRate_ = 0.0f;

	// 調整項目の初期値(保存済みJSONがあればそちらが優先される)
	// 枠が近づいてくる時間(秒。実際の時間)と、その間のゲームの進む速さ(通常の何倍か)
	static constexpr float kDefaultChoiceDuration = 3.0f;
	static constexpr float kDefaultChoiceTimeScale = 0.4f;
	// ゲームの進む速さを変えるときの変わる速さ(大きいほどすぐ切り替わる)
	static constexpr float kDefaultTimeScaleSharpness = 10.0f;
	// 選んだ枠が画面いっぱいに広がるまでの時間(秒)
	static constexpr float kDefaultExpandDuration = 0.35f;
	// 力が続く時間(秒。縁が消えきるまでの時間)
	static constexpr float kDefaultActiveDuration = 20.0f;
	// 縁と色づきが消えていく時間(秒)
	static constexpr float kDefaultEndDuration = 0.4f;
	// 枠を出し始めるときと近づききったときの、プレイヤーから前方への距離(弾の射程 10 より手前で選べるようにする)
	static constexpr float kDefaultStartDistance = 11.0f;
	static constexpr float kDefaultEndDistance = 6.0f;
	// 枠の中心の、プレイヤーの基準位置からの高さ
	static constexpr float kDefaultHeight = 1.4f;
	// 左右の枠の中心の、真ん中からの横のずれ
	static constexpr float kDefaultSideOffset = 2.0f;
	// 枠の横幅・縦幅の半分
	static constexpr float kDefaultHalfWidth = 1.6f;
	static constexpr float kDefaultHalfHeight = 1.1f;
	// 弾が当たったとみなす、枠の中心からの距離(左右の枠の判定が重ならない大きさにする)
	static constexpr float kDefaultHitRadius = 1.3f;
	// 画面全体の色づけの濃さ(見づらくならないよう薄くする)
	static constexpr float kDefaultTintAlpha = 0.12f;
	// 画面の縁の太さ(ピクセル)
	static constexpr float kDefaultBorderThickness = 14.0f;

	// 力の調整項目の初期値
	// プレイヤーの攻撃: 与えるダメージ、防御: 受けるダメージ、速さ: 連射の間隔
	static constexpr float kDefaultPlayerPowerDamageRate = 2.0f;
	static constexpr float kDefaultPlayerGuardDamageTakenRate = 0.5f;
	static constexpr float kDefaultPlayerRapidFireIntervalRate = 0.5f;
	// 敵の攻撃: 与えるダメージ、防御: 受けるダメージ、速さ: 時間の進む速さ
	static constexpr float kDefaultEnemyPowerDamageRate = 1.5f;
	static constexpr float kDefaultEnemyGuardDamageTakenRate = 0.5f;
	static constexpr float kDefaultEnemyRapidTimeRate = 1.3f;

	// 枠を出している間の、中の塗りの濃さ
	static constexpr float kFillAlpha = 0.25f;
	// 枠の縁の太さ(枠の画面上の高さに対する割合)
	static constexpr float kFrameEdgeThicknessRate = 0.07f;
	// 枠の名前の横幅(枠の画面上の横幅に対する割合)と、名前の画像の縦横比(縦 ÷ 横。生成した画像 512 × 160 に合わせる)
	static constexpr float kLabelWidthRate = 0.8f;
	static constexpr float kLabelAspect = 160.0f / 512.0f;
	// 枠を出し始めてから、濃くなりきるまでの時間(秒)
	static constexpr float kFadeInDuration = 0.2f;
	// 選ばなかった枠が消えるまでの時間(秒。広がる時間より短くする)
	static constexpr float kUnchosenFadeDuration = 0.2f;
	// 枠を出している間に明るさを揺らす速さ(1秒あたりの位相の進み、ラジアン)と、揺らす幅
	static constexpr float kPulseSpeed = 8.0f;
	static constexpr float kPulseAmount = 0.15f;
	// 枠がカメラの前にあるとみなす、カメラの前方ベクトルに沿った距離の下限
	static constexpr float kMinForwardDistance = 0.5f;
	// レールの向きが真上・真下で水平の向きが決まらないとみなす長さ
	static constexpr float kMinHorizontalLength = 0.001f;
	// 水平の向きが決まらないときに使う前方
	static constexpr Vector3 kFallbackForward = {0.0f, 0.0f, 1.0f};
	// 枠の横の位置(左・右・1つだけのとき)
	static constexpr float kLeftSide = -1.0f;
	static constexpr float kRightSide = 1.0f;
	static constexpr float kCenterSide = 0.0f;
	// 画面の中央を基準にして名前を置くときの基準点
	static constexpr Vector2 kCenterAnchor = {0.5f, 0.5f};
	// 縁の辺の数
	static constexpr int kEdgeCount = 4;
};
