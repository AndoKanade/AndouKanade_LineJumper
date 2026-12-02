#pragma once
#include "MyMath.h"
#include "objects/FrameKind.h"
#include <array>
#include <memory>

// 前方宣言
class Sprite;
class SpriteCommon;

/// <summary>
/// 枠を選んだとき・選ばなかった枠の力が敵に付いたときに、画面を斜めに横切るカットイン
/// 黒い地に枠の色の線が入った帯が画面の外から滑り込み、枠のマークと傾けた太い文字(「ATTACK UP!」など)を見せてから、反対側へ抜けていく。
/// プレイヤーの帯は右から入って画面の上寄りに、敵の帯は左から入って画面の下寄りに出す(同時に出すと向かい合って見える)。
/// 出している間は画面を少し暗くし、ゲームをゆっくりにする(カメラ・照準には掛けない)。
/// 時間はゆっくりにしていない、実際の時間で進める。
/// </summary>
class FrameCutIn{
public:
	FrameCutIn();
	~FrameCutIn();

	// テクスチャの読み込みとスプライトの生成
	void Initialize(SpriteCommon* spriteCommon);
	// 出しているカットインをすべて消し、ゲームの速さを元に戻す(やり直し・Edit へ戻ったとき用)
	void Reset();

	/// <summary>
	/// プレイヤーが枠を選んだときのカットインを出す(枠の色で画面を一瞬光らせる)
	/// </summary>
	/// <param name="kind">選んだ枠の種類</param>
	void PlayPlayer(int kind);

	/// <summary>
	/// 選ばなかった枠の力が敵に付いたときのカットインを出す
	/// </summary>
	/// <param name="kinds">敵に付いた枠の種類(付いた種類を true。帯の線は最初の種類の色にする)</param>
	/// <param name="delay">出し始めるまで待つ時間(秒。プレイヤーのカットインと同時に出すときに、少し遅らせて重ならないようにする)</param>
	void PlayEnemy(const std::array<bool,FrameKind::Count>& kinds,float delay);

	/// <summary>
	/// カットインの動きを進める
	/// </summary>
	/// <param name="deltaTime">経過時間(秒。ゆっくりにしていない、実際の時間)</param>
	void Update(float deltaTime);

	// 描画処理(スプライト共通の描画前処理も含む。出していないときは何もしない)
	void Draw();

	// ゲームの進む速さ(通常の何倍か。カットインを出している間はゆっくりにする)
	float GetWorldTimeScale() const{ return timeScale_; }

private:
	// 帯の種類(プレイヤー・敵)
	enum LaneIndex{
		PlayerLane,
		EnemyLane,
		LaneCount
	};

	// 文字の種類(プレイヤーの3種類と、敵の1種類。並びは FrameKind::Kind の後に敵)
	static constexpr int kEnemyTextIndex = FrameKind::Count;
	static constexpr int kTextCount = FrameKind::Count + 1;

	// 1本の帯の状態
	struct Lane{
		bool isActive = false;  // 出しているか(待っている間も含む)
		float delay = 0.0f;     // 出し始めるまでの残り時間(秒)
		float timer = 0.0f;     // 出し始めてからの経過時間(秒)
		std::array<bool,FrameKind::Count> kinds = {}; // 帯に出すマークの種類
		int textIndex = 0;      // 帯に出す文字の種類
		Vector4 color = {1.0f, 1.0f, 1.0f, 1.0f}; // 帯の線の色
	};

	// 帯ごとの、出し方の決まり(画面上の高さ・傾き・入ってくる向き・マークと文字の位置)
	struct LaneLayout{
		float centerYRate;  // 帯の中心の高さ(画面の高さに対する割合)
		float angle;        // 帯の傾き(ラジアン。正で右下がり)
		float enterSign;    // 入ってくる側(+1: 右から、-1: 左から)
		float iconOffset;   // 帯の中心から、帯に沿ってマークを置く位置(ピクセル。正で右側)
		float textOffset;   // 帯の中心から、帯に沿って文字を置く位置(ピクセル。正で右側)
		bool isFlipped;     // 帯の画像を左右反転するか(網点を入ってくる側の反対に置く)
	};

	// 1本の帯の、今の濃さ(0〜1。入る・抜けるときに変える)を求める
	static float ComputeEnvelope(const Lane& lane);
	// 帯・マーク・文字のスプライトを置く
	void LayoutLane(int laneIndex);
	// 帯に沿って、帯の中心から指定した距離の位置を求める
	static Vector2 AlongBand(const LaneLayout& layout,float distance);
	// スプライトを中心・大きさ・回転・色で置き、行列を更新する
	static void PlaceSprite(Sprite& sprite,const Vector2& center,const Vector2& size,float rotation,const Vector4& color);

	SpriteCommon* spriteCommon_ = nullptr;

	std::array<Lane,LaneCount> lanes_;
	// 帯ごとの帯・マーク(種類ごと)のスプライトと、文字のスプライト(帯ごとに使う文字が違うため、まとめて持つ)
	std::array<std::unique_ptr<Sprite>,LaneCount> bands_;
	std::array<std::array<std::unique_ptr<Sprite>,FrameKind::Count>,LaneCount> icons_;
	std::array<std::unique_ptr<Sprite>,kTextCount> texts_;
	// 画面全体を暗くするスプライトと、枠を選んだ瞬間に枠の色で光らせるスプライト
	std::unique_ptr<Sprite> dim_;
	std::unique_ptr<Sprite> flash_;

	// 枠の色で光らせている残り時間(秒)と、その色
	float flashTimer_ = 0.0f;
	Vector4 flashColor_ = {1.0f, 1.0f, 1.0f, 1.0f};
	// ゲームの進む速さ(目標の速さへ少しずつ近づける)
	float timeScale_ = 1.0f;
	// 今のフレームで描くか(帯ごと・暗くする・光らせる)
	std::array<bool,LaneCount> isLaneVisible_ = {};
	bool isDimVisible_ = false;
	bool isFlashVisible_ = false;

	// 帯ごとの出し方(並びは LaneIndex と同じ)
	static constexpr LaneLayout kLaneLayouts[LaneCount] = {
		{0.32f, -0.12f, 1.0f, 430.0f, -110.0f, false},
		{0.68f, 0.12f, -1.0f, -430.0f, 110.0f, true},
	};

	// 帯が入ってくる時間・出している時間の終わり・抜けきる時間(秒。出し始めてからの経過時間)
	static constexpr float kSlideInDuration = 0.14f;
	static constexpr float kHoldEndTime = 0.75f;
	static constexpr float kEndTime = 0.92f;
	// 帯が入ってくる・抜けていく距離(ピクセル。帯に沿って画面の外まで動かす)
	static constexpr float kSlideDistance = 2200.0f;
	// マークが帯より遅れて入ってくる時間と、入ってくるときの大きさの倍率(大きくから元の大きさへ)・元に戻るまでの時間
	static constexpr float kIconDelay = 0.06f;
	static constexpr float kIconPopScale = 1.5f;
	static constexpr float kIconPopDuration = 0.18f;
	// マークを2つ並べるときの間隔(ピクセル。帯に沿って並べる)
	static constexpr float kIconSpacing = 190.0f;
	// 文字が帯より遅れて出る時間と、出るときの大きさの倍率(叩きつけるように大きくから元の大きさへ)・元に戻るまでの時間
	static constexpr float kTextDelay = 0.1f;
	static constexpr float kTextSlamScale = 1.8f;
	static constexpr float kTextSlamDuration = 0.12f;

	// 帯・マーク・文字の表示の大きさ(ピクセル。帯と文字は生成した画像 2400 × 280・1400 × 260 と同じ縦横比)
	static constexpr Vector2 kBandSize = {2300.0f, 268.0f};
	static constexpr Vector2 kIconSize = {210.0f, 210.0f};
	static constexpr Vector2 kTextSize = {780.0f, 145.0f};

	// 画面を暗くする濃さ
	static constexpr float kDimAlpha = 0.35f;
	// 枠を選んだ瞬間に光らせる濃さと、消えるまでの時間(秒)
	static constexpr float kFlashAlpha = 0.5f;
	static constexpr float kFlashDuration = 0.15f;
	// カットインを出している間のゲームの進む速さ(通常の何倍か)と、速さの変わる速さ(大きいほどすぐ切り替わる)
	static constexpr float kCutInTimeScale = 0.25f;
	static constexpr float kTimeScaleSharpness = 15.0f;

	// 半分を求めるときの割合(マークを並べたときに、並びの真ん中を帯に沿った位置に合わせる)
	static constexpr float kHalf = 0.5f;
	// 画面の真ん中(画面の幅・高さに対する割合)と、画像の中心を基準点にする値
	static constexpr float kCenterXRate = 0.5f;
	static constexpr Vector2 kCenterAnchor = {0.5f, 0.5f};
};
