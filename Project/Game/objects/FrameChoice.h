#pragma once

#include "MyMath.h"
#include "objects/FrameKind.h"
#include <array>
#include <memory>

// 前方宣言
namespace Engine{
	class Obj3D;
	class Obj3dCommon;
	class Sprite;
	class SpriteCommon;
}
class PlayerBulletManager;

/// <summary>
/// 戦いの途中で目の前に出す「枠」の選択と、選んだ枠の力
/// 枠を出す制御点を通ると、レールの少し先に左右2つの枠が立つ(枠を選ぶまでの間はゲームをゆっくりにする)。
/// 枠はその場に固定した3Dの板で描くため、近づくにつれて大きくなり、手前の物には隠れる。
/// 弾を当てた枠は、その瞬間に画面上の同じ位置の2Dの絵へ切り替え、画面いっぱいに広げて画面の縁にし、画面全体をその枠の色に色づける。
/// 選んだ枠の力はプレイヤーに、選ばなかった枠の力は敵に付く。どちらも撃たないまま枠のそばを通り過ぎたら、出した枠の力はすべて敵に付く。
/// 力が付いている間は、画面のまわりに枠の色の枠を出し、画面の右下の札のゲージで力の残り時間を見せる。ゲージが空になると力も消える。
/// </summary>
class FrameChoice{
public:
	// 敵に力を渡した枠(敵に力が付いた瞬間の演出に使う)
	struct GivenFrame{
		int kind = FrameKind::kNone;          // 枠の種類
		Engine::Vector3 center = {0.0f, 0.0f, 0.0f}; // 枠の中心(ワールド座標)
		Engine::Vector4 color = {1.0f, 1.0f, 1.0f, 1.0f}; // 枠の色
	};
	// 敵に力を渡す枠の最大の数(左右の枠をどちらも渡したとき)
	static constexpr int kMaxGivenFrameCount = 2;

	FrameChoice();
	~FrameChoice();

	/// <summary>
	/// 初期化処理(モデル・テクスチャの読み込み、3Dの板・スプライトの生成と、調整項目の登録)
	/// </summary>
	/// <param name="objCommon">3Dオブジェクト共通部</param>
	/// <param name="spriteCommon">スプライト共通部</param>
	/// <param name="paramGroup">調整項目を登録する GlobalVariables のグループ名</param>
	void Initialize(Engine::Obj3dCommon* objCommon,Engine::SpriteCommon* spriteCommon,const char* paramGroup);

	// 何も出ていない状態に戻し、プレイヤー・敵に付いている力も消す(やり直し・Edit へ戻ったとき用)
	void Reset();

	/// <summary>
	/// ステージが終わったときに、プレイヤー・敵に付いている力をすぐ消す
	/// プレイヤーに力が付いていたときは、画面のまわりの枠を白く光らせて外へ広げながら消し、札はゲージを空にしながら右へ抜けさせる
	/// ゲームが止まっている間(大ジャンプでスタート台へ戻る間など)も消える動きを進めるため、IsReleasing() の間は Update() に実際の時間を渡す
	/// </summary>
	void Release();
	// ステージが終わって、画面のまわりの枠・札を消している最中か
	bool IsReleasing() const{ return state_ == State::Releasing; }

	// 枠を立てる、プレイヤーからレールに沿って先の距離を取得(調整項目)
	float GetPlaceDistance() const;

	/// <summary>
	/// 枠を立て始める(前に付いていた力は、プレイヤー・敵ともここで消す)
	/// </summary>
	/// <param name="leftKind">左の枠の種類(FrameKind::kNone なら出さない)</param>
	/// <param name="rightKind">右の枠の種類(FrameKind::kNone なら出さない)</param>
	/// <param name="anchorPosition">枠を立てるレールの上の位置(左右の枠の真ん中の足元)</param>
	/// <param name="anchorForward">枠を立てる位置でのレールの進む向き(枠はこの向きから来るプレイヤーの方へ向ける)</param>
	void Begin(int leftKind,int rightKind,const Engine::Vector3& anchorPosition,const Engine::Vector3& anchorForward);

	/// <summary>
	/// 更新処理(枠の見た目・弾との当たり判定・通り過ぎたかの判定・縁の残り時間を進める)
	/// </summary>
	/// <param name="deltaTime">経過時間(秒。ゆっくりにしていない、実際の時間)</param>
	/// <param name="basePosition">プレイヤーの基準位置(枠のそばを通り過ぎたかを調べる)</param>
	/// <param name="cameraPosition">カメラの位置(カメラの後ろにある枠は、画面上の範囲を求めない)</param>
	/// <param name="cameraForward">カメラの前方ベクトル</param>
	/// <param name="viewProjection">カメラのビュー・プロジェクション行列(選んだ枠の画面上の範囲を求める)</param>
	/// <param name="bullets">プレイヤーの弾(当たった枠を選ぶ)</param>
	void Update(float deltaTime,const Engine::Vector3& basePosition,const Engine::Vector3& cameraPosition,const Engine::Vector3& cameraForward,const Engine::Matrix4x4& viewProjection,PlayerBulletManager& bullets);

	// 3D空間に立てた枠を描く(半透明なので、不透明な3Dオブジェクトの後に描く)
	void Draw3D();
	// 選んだ枠が広がる2Dの絵と、画面の縁・色づけを描く(スプライト共通の描画前処理も含む)
	void Draw2D();

	/// <summary>
	/// このフレームで枠が選ばれたかを取得し、選ばれていれば選ばれた枠の中心を返す(1回取得したら消える。選んだ瞬間の演出に使う)
	/// </summary>
	/// <param name="outPosition">選ばれた枠の中心(ワールド座標)</param>
	bool ConsumeChosen(Engine::Vector3& outPosition);

	/// <summary>
	/// このフレームで敵に力が付いたかを取得し、付いていれば敵に力を渡した枠を返す(1回取得したら消える。敵に力が付いた瞬間の演出に使う)
	/// </summary>
	/// <param name="outFrames">敵に力を渡した枠(先頭から戻り値の数だけ入れる)</param>
	/// <returns>敵に力を渡した枠の数(付いていなければ0)</returns>
	int ConsumeEnemyPowered(std::array<GivenFrame,kMaxGivenFrameCount>& outFrames);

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

	// 枠を立てていて、撃って選べる最中か(枠の案内を出すのに使う)
	bool IsChoosing() const{ return state_ == State::Choosing; }
	// 今立てている枠の数(左右に2つ並べているときは2。枠の案内を出し分けるのに使う)
	int GetChoosingFrameCount() const;
	// プレイヤーに枠の力が付いているか
	bool HasPlayerPower() const{ return hasPower_ && FrameKind::IsValid(playerKind_); }
	// プレイヤーに付いている枠の力の種類(付いていなければ FrameKind::kNone。選んだ瞬間のカットインに使う)
	int GetPlayerPowerKind() const{ return playerKind_; }

	/// <summary>
	/// 敵に付いている枠の力の色を取得する(敵の体を光らせて、力が付いていることを見せるのに使う)
	/// 2つ以上付いているときは、一定の時間ごとに順に切り替える
	/// </summary>
	/// <param name="outColor">敵に付いている枠の色</param>
	/// <returns>敵に力が付いているときtrue</returns>
	bool GetEnemyPowerColor(Engine::Vector4& outColor) const;

private:
	// 枠の選択の段階
	enum class State{
		Idle,      // 何も出ていない(付いている力が残っていることはある)
		Choosing,  // 枠が立っている(撃って選ぶ)
		Expanding, // 選んだ枠が画面いっぱいへ広がり、選ばなかった枠が消えていく
		Active,    // 選んだ枠の力が付いていて、画面のまわりの枠と残り時間の札を出している
		Ending,    // 色づきが消えていく
		Releasing  // ステージが終わって力を消し、画面のまわりの枠・札がはじけるように消えていく
	};

	// 1つの枠
	struct Frame{
		int kind = FrameKind::kNone; // 枠の種類(FrameKind::kNone なら出していない)
		Engine::Vector3 center = {0.0f, 0.0f, 0.0f}; // 3D空間の中心(立てたら動かさない)
		bool isOnScreen = false;     // 画面上の範囲が求まったか(カメラの前にあるか)
		Engine::Vector2 screenMin = {0.0f, 0.0f}; // 画面上の左上(ピクセル)
		Engine::Vector2 screenMax = {0.0f, 0.0f}; // 画面上の右下(ピクセル)
	};

	// 1つの枠を3D空間に描く板(中の塗り・縁の4辺・マーク)
	struct FrameObjects{
		std::unique_ptr<Engine::Obj3D> fill;
		std::array<std::unique_ptr<Engine::Obj3D>,4> edges;
		std::unique_ptr<Engine::Obj3D> label;
	};

	// 選んだ枠を2Dで描くスプライト(中の塗り・縁の4辺・マーク)
	struct FrameSprites{
		std::unique_ptr<Engine::Sprite> fill;
		std::array<std::unique_ptr<Engine::Sprite>,4> edges;
		std::array<std::unique_ptr<Engine::Sprite>,FrameKind::Count> labels;
	};

	// 調整項目の値をまとめて読む
	struct Params{
		float maxChoiceDuration;
		float choiceTimeScale;
		float timeScaleSharpness;
		float expandDuration;
		float activeDuration;
		float endDuration;
		float height;
		float sideOffset;
		float halfWidth;
		float halfHeight;
		float edgeThickness;
		float hitRadius;
		float tintAlpha;
		float borderThickness;
	};
	Params LoadParams() const;

	// 立てた枠の3Dの板の位置・向き・色を決める
	void UpdateFrameObjects(const Params& params,float alpha,float pulse);
	// 枠の4つの角を画面上へ写し、画面上の範囲を求め直す
	void UpdateScreenRects(const Params& params,const Engine::Vector3& cameraPosition,const Engine::Vector3& cameraForward,const Engine::Matrix4x4& viewProjection);
	// 選んだ枠が広がる2Dの絵と、画面の縁・色づけのスプライトを置く
	void UpdateSprites(const Params& params);
	// 指定した枠を選び、選ばなかった枠の力を敵に付ける
	void Choose(int frameIndex);
	// 枠を選ばないまま通り過ぎたときに、出した枠の力をすべて敵に付ける
	void GiveAllToEnemy();
	// 付いている力をプレイヤー・敵とも消す
	void ClearPowers();

	/// <summary>
	/// 長方形の縁の4辺を描くスプライトを並べる(左上から時計回りに消していく)
	/// </summary>
	/// <param name="edges">縁の4辺のスプライト</param>
	/// <param name="screenMin">長方形の左上(ピクセル)</param>
	/// <param name="screenMax">長方形の右下(ピクセル)</param>
	/// <param name="thickness">縁の太さ(ピクセル)</param>
	/// <param name="remainingRate">縁の残りの割合(1: すべて残っている、0: 消えた)</param>
	/// <param name="color">縁の色</param>
	static void LayoutEdges(std::array<std::unique_ptr<Engine::Sprite>,4>& edges,const Engine::Vector2& screenMin,const Engine::Vector2& screenMax,float thickness,float remainingRate,const Engine::Vector4& color);
	// スプライトを左上と大きさで置き、色を付けて行列を更新する
	static void PlaceSprite(Engine::Sprite& sprite,const Engine::Vector2& leftTop,const Engine::Vector2& size,const Engine::Vector4& color);
	// 3Dの板を中心・半分の大きさ・色で置き、行列を更新する(向きは枠の向き)
	void PlaceQuad(Engine::Obj3D& obj,const Engine::Vector3& center,float halfWidth,float halfHeight,const Engine::Vector4& color) const;
	// 3Dの板を今のカメラで描く
	static void DrawQuad(Engine::Obj3D& obj);

	Engine::SpriteCommon* spriteCommon_ = nullptr;
	// 調整項目を登録した GlobalVariables のグループ名
	const char* paramGroup_ = nullptr;

	// 今の段階と、その段階に入ってからの経過時間(秒)
	State state_ = State::Idle;
	float stateTimer_ = 0.0f;
	// ゲームの進む速さ(目標の速さへ少しずつ近づける)
	float timeScale_ = 1.0f;

	// 水平の向きが決まらないときに使う前方(forward_ の初期値に使うため、forward_ より前で宣言する)
	static constexpr Engine::Vector3 kFallbackForward = {0.0f, 0.0f, 1.0f};

	// 枠を立てた位置(左右の枠の真ん中の足元)と、プレイヤーが来る向き(水平)・プレイヤーから見た右(水平)・板の Y 軸回転
	Engine::Vector3 anchor_ = {0.0f, 0.0f, 0.0f};
	Engine::Vector3 forward_ = kFallbackForward;
	Engine::Vector3 right_ = {1.0f, 0.0f, 0.0f};
	float yaw_ = 0.0f;

	// 左右の枠
	std::array<Frame,2> frames_;
	// 選ばれた枠の番号(-1: まだ選ばれていない)
	int chosenIndex_ = -1;
	// 選ばれた枠が広がり始めたときの画面上の範囲
	Engine::Vector2 expandStartMin_ = {0.0f, 0.0f};
	Engine::Vector2 expandStartMax_ = {0.0f, 0.0f};
	// このフレームで選ばれたか(選んだ瞬間の演出用。取得したら消す)
	bool isChosenPending_ = false;
	// このフレームで敵に力が付いたか(敵に力が付いた瞬間の演出用。取得したら消す)
	bool isEnemyPoweredPending_ = false;

	// プレイヤー・敵に付いている力(プレイヤーは1つ、敵は選ばれなかった枠すべて)
	int playerKind_ = FrameKind::kNone;
	std::array<bool,FrameKind::Count> enemyKinds_ = {};
	// 力が付いてからの経過時間(秒。縁の残り・力が消えるまでの時間に使う)
	float powerTimer_ = 0.0f;
	// 付いている力が残っているか
	bool hasPower_ = false;

	// 左右の枠の3Dの板と、選んだ枠の2Dのスプライト、画面全体の色づけのスプライト
	std::array<FrameObjects,2> frameObjects_;
	std::array<FrameSprites,2> frameSprites_;
	std::unique_ptr<Engine::Sprite> tint_;
	// 力が付いている間に画面のまわりに出す枠と、画面の右下に出す残り時間の札(札・枠のマーク(種類ごと)・ゲージ)
	std::unique_ptr<Engine::Sprite> borderFrame_;
	std::unique_ptr<Engine::Sprite> tag_;
	std::array<std::unique_ptr<Engine::Sprite>,FrameKind::Count> tagIcons_;
	std::unique_ptr<Engine::Sprite> tagGauge_;
	// 画面のまわりの枠と札に出す枠の種類
	int borderKind_ = FrameKind::kNone;
	// ステージが終わって消している、プレイヤーに付いていた力の種類と、消し始めたときのゲージの残り(0〜1)
	int releaseKind_ = FrameKind::kNone;
	float releaseRemainingRate_ = 0.0f;
	// 今のフレームで描くかどうか(3Dの枠・選んだ枠の2Dの絵・画面のまわりの枠と札・色づけ)
	std::array<bool,2> isFrameObjectVisible_ = {};
	bool isChosenSpriteVisible_ = false;
	bool isBorderVisible_ = false;
	bool isTintVisible_ = false;

	// 調整項目の初期値(保存済みJSONがあればそちらが優先される)
	// 枠を立てる、プレイヤーからレールに沿って先の距離(弾の射程 10 より少し先に立て、近づきながら選べるようにする)
	static constexpr float kDefaultPlaceDistance = 14.0f;
	// 枠を通り過ぎないまま選べる最大の時間(秒。実際の時間。レールの終点で止まったときなどに、枠が残り続けないようにする)
	static constexpr float kDefaultMaxChoiceDuration = 10.0f;
	// 枠を選んでいる間のゲームの進む速さ(通常の何倍か)
	static constexpr float kDefaultChoiceTimeScale = 0.4f;
	// ゲームの進む速さを変えるときの変わる速さ(大きいほどすぐ切り替わる)
	static constexpr float kDefaultTimeScaleSharpness = 10.0f;
	// 選んだ枠が画面いっぱいに広がるまでの時間(秒)
	static constexpr float kDefaultExpandDuration = 0.35f;
	// 力が続く時間(秒。残り時間の札のゲージが空になるまでの時間)
	static constexpr float kDefaultActiveDuration = 20.0f;
	// 色づきが消えていく時間(秒)
	static constexpr float kDefaultEndDuration = 0.4f;
	// 枠の中心の、レールからの高さ
	static constexpr float kDefaultHeight = 1.6f;
	// 左右の枠の中心の、真ん中からの横のずれ
	static constexpr float kDefaultSideOffset = 2.0f;
	// 枠の横幅・縦幅の半分
	static constexpr float kDefaultHalfWidth = 1.6f;
	static constexpr float kDefaultHalfHeight = 1.1f;
	// 枠の縁の太さ
	static constexpr float kDefaultEdgeThickness = 0.14f;
	// 弾が当たったとみなす、枠の中心からの距離(左右の枠の判定が重ならない大きさにする)
	static constexpr float kDefaultHitRadius = 1.3f;
	// 画面全体の色づけの濃さ(見づらくならないよう薄くする)
	static constexpr float kDefaultTintAlpha = 0.12f;
	// 選んだ枠が画面いっぱいに広がりきったときの縁の太さ(ピクセル)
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

	// 枠の中の塗りの濃さ
	static constexpr float kFillAlpha = 0.25f;
	// 縁・マークを中の塗りより手前(プレイヤーの側)へ出す量(同じ面に重ねるとちらつくため)
	static constexpr float kEdgeDepthOffset = 0.01f;
	static constexpr float kLabelDepthOffset = 0.02f;
	// 枠のマークの高さ(枠の縦幅に対する割合)と、マークの画像の縦横比(縦 ÷ 横。生成した画像 256 × 256 に合わせる)
	static constexpr float kLabelHeightRate = 0.85f;
	static constexpr float kLabelAspect = 256.0f / 256.0f;
	// 2Dの絵にしたときの縁の太さ(枠の画面上の高さに対する割合。3Dの縁の太さ ÷ 枠の縦幅 に近い値にする)
	static constexpr float kScreenEdgeThicknessRate = 0.07f;
	// 敵に2つ以上の力が付いているときに、敵の体の色を次の力の色へ切り替える間隔(秒)
	static constexpr float kEnemyPowerColorCycleDuration = 0.6f;
	// 枠を立ててから、濃くなりきるまでの時間(秒)
	static constexpr float kFadeInDuration = 0.25f;
	// 選ばなかった枠が消えるまでの時間(秒。広がる時間より短くする)
	static constexpr float kUnchosenFadeDuration = 0.2f;
	// 枠を立てている間に中の塗りの濃さを揺らす速さ(1秒あたりの位相の進み、ラジアン)と、揺らす幅
	static constexpr float kPulseSpeed = 8.0f;
	static constexpr float kPulseAmount = 0.15f;
	// プレイヤーが枠の面をこの距離だけ越えたら、通り過ぎたとみなす
	static constexpr float kPassDistance = 0.0f;
	// 枠がカメラの前にあるとみなす、カメラの前方ベクトルに沿った距離の下限
	static constexpr float kMinForwardDistance = 0.5f;
	// レールの向きが真上・真下で水平の向きが決まらないとみなす長さ
	static constexpr float kMinHorizontalLength = 0.001f;
	// 枠の横の位置(左・右・1つだけのとき)
	static constexpr float kLeftSide = -1.0f;
	static constexpr float kRightSide = 1.0f;
	static constexpr float kCenterSide = 0.0f;
	// 画面の中央を基準にしてマークを置くときの基準点
	static constexpr Engine::Vector2 kCenterAnchor = {0.5f, 0.5f};
	// 縁の辺の数
	static constexpr int kEdgeCount = 4;
	// 半分を求めるときの割合
	static constexpr float kHalf = 0.5f;
	// 画面のまわりの枠が出始めるときの大きさの倍率(少し大きくから画面の大きさへ縮めて、はめ込むように見せる)と、はまるまでの時間(秒)
	static constexpr float kBorderAppearScale = 1.06f;
	static constexpr float kBorderAppearDuration = 0.2f;
	// 力の残りがこの時間(秒)より少なくなったら、画面のまわりの枠と札を点滅させる
	static constexpr float kWarnDuration = 3.0f;
	// 点滅の速さ(1秒あたりの位相の進み、ラジアン)と、点滅で一番薄くするときの濃さ
	static constexpr float kWarnBlinkSpeed = 18.0f;
	static constexpr float kWarnMinAlpha = 0.35f;
	// ステージが終わって力を消すときの、枠・札が消えきるまでの時間(秒)と、枠を外へ広げる倍率、出始めに白く光らせる割合
	static constexpr float kReleaseDuration = 0.5f;
	static constexpr float kReleaseScale = 1.25f;
	static constexpr float kReleaseFlashRate = 0.8f;
	// 残り時間の札の大きさ(生成した画像 560 × 130 と同じ)と、画面の右下の角からの余白(ピクセル)
	static constexpr Engine::Vector2 kTagSize = {560.0f, 130.0f};
	static constexpr float kTagMargin = 32.0f;
	// 札が出始めるときに、画面の右の外から滑り込ませる距離(ピクセル)
	static constexpr float kTagSlideDistance = 640.0f;
	// 札の左上から見た、枠のマークの中心と大きさ(ピクセル)
	static constexpr Engine::Vector2 kTagIconCenter = {92.0f, 65.0f};
	static constexpr float kTagIconSize = 112.0f;
	// 札の左上から見た、ゲージの溝の左上と大きさ(ピクセル。tools/generate_frame_cutin_assets.py の TAG_GAUGE_SLOT と同じ値)
	static constexpr Engine::Vector2 kTagGaugeLeftTop = {166.0f, 72.0f};
	static constexpr Engine::Vector2 kTagGaugeSize = {340.0f, 26.0f};
};
