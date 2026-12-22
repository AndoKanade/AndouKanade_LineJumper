#pragma once

#include "MyMath.h"
#include "MeshParticleSystem.h"
#include <cstdint>
#include <functional>
#include <memory>
#include <random>
#include <vector>

// 前方宣言
namespace Engine{
	class Obj3dCommon;
}

/// <summary>
/// インクのしぶき・的の破片・撃破時の閃光・被弾の火花・ボスの予備動作の光の粒の演出
/// 出し方(数・速さ・ばらつき)をここで決め、動かすのと描くのは GPU のパーティクル(MeshParticleSystem)で行う。
/// 種類ごとに決まった数だけ使い回し、空きが無いときは一番古いものを上書きする。
/// インクのしぶきは、着地を調べる処理(SetLandingHandler)を渡すと、面に着いたところにインクを塗って消える。
/// 種類ごとのモデルは InkEffectManager.cpp の先頭の表で決めている(配布モデルから差し替えるときはそこを書き換える)。
/// </summary>
class InkEffectManager{
public:
	/// <summary>
	/// しぶきの着地を調べる処理の型
	/// 移動前の座標・移動後の座標・塗るインクの半径を受け取り、面に着いてインクを塗ったら true を返す
	/// </summary>
	using LandingHandler = std::function<bool(const Engine::Vector3& from,const Engine::Vector3& to,float inkRadius)>;

	InkEffectManager();
	~InkEffectManager();

	// 初期化処理(モデルの読み込みと、GPU のパーティクルの生成)
	void Initialize(Engine::Obj3dCommon* objCommon);

	// 出ている演出をすべて消す
	void Reset();

	/// <summary>
	/// しぶきの着地を調べる処理を設定する(設定しなければ、しぶきは何にも着かずに寿命まで飛ぶ)
	/// しぶきは GPU で動かしているため、surfaceHeight の高さを上から下へ横切ったしぶきだけを handler で調べる
	/// (調べられるのは水平な面1枚だけ。横切ったフレームの次のフレームに調べる)
	/// </summary>
	/// <param name="surfaceHeight">着地を調べる面の高さ</param>
	/// <param name="handler">着地を調べる処理</param>
	void SetLandingHandler(float surfaceHeight,LandingHandler handler);

	/// <summary>
	/// 的を壊したときの演出(破片・インクのしぶき・閃光)
	/// 連鎖が続いているほど、破片・しぶきを多く速くし、閃光を大きくする
	/// </summary>
	/// <param name="position">壊れた的の座標</param>
	/// <param name="comboBeforeBreak">この的を壊す前までの連鎖数(連鎖と関係ない演出では0のままにして一番控えめな量で出す)</param>
	void EmitTargetBreak(const Engine::Vector3& position,int comboBeforeBreak = 0);

	/// <summary>
	/// 指定した向きへ飛び散るインクのしぶき(弾を撃ったときの手元など)
	/// </summary>
	/// <param name="position">しぶきが出る座標</param>
	/// <param name="direction">飛び散る向き(正規化済み)</param>
	/// <param name="count">しぶきの数</param>
	void EmitInkSplash(const Engine::Vector3& position,const Engine::Vector3& direction,int count);

	/// <summary>
	/// レールを進んでいる間、足元から後ろへ飛ぶインクのしぶき(1回の呼び出しで1粒)
	/// </summary>
	/// <param name="position">足元の座標</param>
	/// <param name="backward">進行方向の逆向き(正規化済み)</param>
	void EmitRailTrail(const Engine::Vector3& position,const Engine::Vector3& backward);

	/// <summary>
	/// 出発の合図(足元やゲート)から、周り一面へ高く弧を描いて飛び散るインクのしぶき
	/// 長く飛ばして落ちてくるようにし、着地を調べる処理を設定していれば落ちたところにインクを塗る
	/// </summary>
	/// <param name="position">しぶきが出る座標(足元)</param>
	/// <param name="count">しぶきの数</param>
	void EmitLaunchBurst(const Engine::Vector3& position,int count);

	/// <summary>
	/// 最後のミスで自機が敵のインク(ピンク)になって弾け飛ぶしぶきと閃光(やられ演出)
	/// 全方向へ大きく飛び散らせる。しぶきは何かに着いても塗らない(スタート台をピンクに塗らないようにする)
	/// </summary>
	/// <param name="position">弾ける中心の座標(自機の体の中心)</param>
	void EmitDefeatBurst(const Engine::Vector3& position);

	/// <summary>
	/// ゴールの的を壊したときの演出(普通の的より大きな破片・多くのしぶき・大きな閃光)
	/// ステージクリアの瞬間なので、普通の的よりはっきり派手にする
	/// </summary>
	/// <param name="position">壊れたゴールの的の座標</param>
	void EmitGoalBreak(const Engine::Vector3& position);

	/// <summary>
	/// 雑魚敵を倒したときの演出(敵の体の色の破片・敵のインクのしぶき・閃光)
	/// 的を壊したときより大きく速く飛び散らせ、体力のある相手を倒した手応えを見せる
	/// </summary>
	/// <param name="position">倒れた敵の体の中心</param>
	void EmitEnemyBreak(const Engine::Vector3& position);

	/// <summary>
	/// 鍵の的を壊したときに、壊れた的から出てくるレールの始点へ向かって飛ぶ光の粒の筋
	/// 粒ごとに着くまでの時間を変えて、的からレールへ光が流れていくように見せ、どのレールが出たかを目で追えるようにする
	/// </summary>
	/// <param name="from">壊れた鍵の的の座標</param>
	/// <param name="to">出てくるレールの、管が伸び始める位置</param>
	void EmitRailUnlockStreak(const Engine::Vector3& from,const Engine::Vector3& to);

	/// <summary>
	/// 最後のステージへ続く通路の壁が壊れたときの演出(ゴールの的を壊したときと同じ大きさで、破片だけを壁の色にする)
	/// </summary>
	/// <param name="position">壁の中心の座標</param>
	/// <param name="barrierColor">壁の色</param>
	void EmitBarrierBreak(const Engine::Vector3& position,const Engine::Vector4& barrierColor);

	/// <summary>
	/// 弾が当たったときの火花(敵・ゴールの的・ボスに当たったときと、プレイヤーが被弾したとき)
	/// 四方へ速く飛び散り、重力で落ちながら空気抵抗で減速し、黄色から橙へ変わって小さくなりながら消える
	/// </summary>
	/// <param name="position">火花が出る中心の座標</param>
	void EmitSpark(const Engine::Vector3& position);

	/// <summary>
	/// 体力のある相手(ゴールの的・ボス)に弾が当たったときに、当たった面から跳ねるインクのしぶき
	/// 1発で壊れない相手でも、インクで塗っている手応えが出るようにする(撃ったときのしぶきより大きくし、離れていても見えるようにする)
	/// </summary>
	/// <param name="position">当たった面の座標</param>
	/// <param name="direction">跳ねる向き(当たった面からプレイヤーの方。正規化済み)</param>
	void EmitHitSplash(const Engine::Vector3& position,const Engine::Vector3& direction);

	/// <summary>
	/// ボスが弾を撃つ前の予備動作で、周りから体へ吸い込まれる光の粒
	/// 粒は arriveTime 秒後(撃つ瞬間)にちょうど体の表面へ届く速さで飛ばす(予備動作の間、続けて呼ぶ)
	/// </summary>
	/// <param name="center">ボスの体の中心</param>
	/// <param name="bodyRadius">ボスの体の半径</param>
	/// <param name="arriveTime">撃つまでの残り時間(秒)</param>
	void EmitBossCharge(const Engine::Vector3& center,float bodyRadius,float arriveTime);

	/// <summary>
	/// 敵に枠の力が付いた瞬間に、敵の周りから体へ吸い込まれる光の粒と、その色の閃光・上へ噴き上がるしぶき
	/// 選ばなかった枠の力が敵に入ったことを、その枠の色で見せる(飾りなので、しぶきは面に着いても塗らない)
	/// </summary>
	/// <param name="center">敵の体の中心</param>
	/// <param name="color">敵に付いた枠の色</param>
	void EmitPowerUp(const Engine::Vector3& center,const Engine::Vector4& color);

	/// <summary>
	/// レール・スタート台へ着地したときに、足元から輪の形に広がるインクのしぶき
	/// 水平方向へ等しい角度で広げ、少しだけ上へ跳ねさせる(着地を調べる処理を設定していれば、台に落ちたところにインクを塗る)
	/// </summary>
	/// <param name="position">足元の座標</param>
	void EmitLandingRing(const Engine::Vector3& position);

	/// <summary>
	/// 鍵の的を壊して出たレールの、伸びている管の先端から飛び散るインクのしぶき(管を伸ばしている間、毎フレーム呼ぶ)
	/// </summary>
	/// <param name="position">管の先端の座標</param>
	/// <param name="color">しぶきの色(伸びているレールの管と同じ色にする)</param>
	void EmitRailGrowSplash(const Engine::Vector3& position,const Engine::Vector4& color);

	/// <summary>
	/// 飛んでいる弾から垂れるインクの粒(弾の軌跡。弾ごとに決まった間隔で呼ぶ)
	/// 弾の筋の後ろに小さな粒を残し、重力で垂れ落ちさせる(飾りなので、面に着いても塗らない)
	/// </summary>
	/// <param name="position">弾の座標</param>
	/// <param name="color">弾の色(自分の弾は黄色、敵の弾はピンク)</param>
	void EmitBulletTrail(const Engine::Vector3& position,const Engine::Vector4& color);

	// 移動・回転・縮小・寿命の更新
	void Update(float deltaTime);

	// 出ている演出を描画する
	void Draw();

private:
	// 演出1つ分の種類(動き方と見た目が変わる。MeshParticleSystem に渡す種類の番号と同じ並び)
	enum class Kind : uint32_t{
		Droplet, // インクのしぶき(重力で落ち、飛ぶ向きに伸びる)
		Shard,   // 的の破片(重力で落ち、回転する)
		Flash,   // 撃破時の閃光(その場で広がって消える)
		Spark,   // 被弾の火花(減速しながら落ち、色を変えて小さくなって消える)
		Charge,  // ボスの予備動作の光の粒(体へ向かってまっすぐ飛び、飛ぶ向きに伸びる)
	};
	// 種類の数
	static constexpr size_t kKindCount = 5;

	// 1つ出す(一番古いものから順に上書きする)
	void Spawn(Kind kind,const Engine::MeshParticleSystem::SpawnDesc& desc);

	// 指定した範囲の乱数を返す
	float RandomRange(float min,float max);

	// 各軸が -1〜1 の乱数のベクトルを返す
	Engine::Vector3 RandomVector();

	// しぶき・破片・閃光を動かして描く GPU のパーティクル
	std::unique_ptr<Engine::MeshParticleSystem> particles_;

	// 飛び散り方のばらつきに使う乱数
	std::mt19937 randomEngine_;

	// しぶきの着地を調べる処理
	LandingHandler landingHandler_;

	// 使い回す個数
	// 着地・レールが伸びる先端・当たったときのしぶき・弾の軌跡も同じ種類で出すため、ほかのしぶきを早く上書きしないよう多めにする
	static constexpr uint32_t kDropletCount = 512;
	// 連鎖が続くと的1つで最大 kBreakShardCountMax 個出し、続けて壊すと重なるため多めにする
	static constexpr uint32_t kShardCount = 96;
	static constexpr uint32_t kFlashCount = 8;
	// 火花は1回に kSparkEmitCount 個出すため、同じ時間に8回分出せる数にする
	static constexpr uint32_t kSparkCount = 160;
	// 光の粒は寿命(最大 kChargeMaxLife 秒)の間に出す数より多くする
	static constexpr uint32_t kChargeCount = 64;

	// しぶき・破片に掛ける重力加速度(1秒あたりの下方向への速度変化量)
	static constexpr float kDropletGravity = 12.0f;
	static constexpr float kShardGravity = 14.0f;
	// しぶきを飛ぶ向きへ伸ばす割合(速さ1あたり)と、その上限
	// しずく形のモデルは尾の分だけ球より長いため、球のときより控えめに伸ばす
	static constexpr float kDropletStretchPerSpeed = 0.15f;
	static constexpr float kDropletMaxStretch = 2.0f;
	// 縮み始めるまでの寿命の割合(これを過ぎると小さくなりながら消える)
	static constexpr float kShrinkStartRate = 0.5f;
	// 閃光が最大まで広がったときの大きさ(開始時の何倍か)
	static constexpr float kFlashExpandScale = 4.0f;
	// 速さがこれ未満のときは向きが定まらないため、しぶきを伸ばさない
	static constexpr float kMinStretchSpeed = 0.001f;

	// 的を壊したときの量が一番多くなる連鎖数(壊す前までの連鎖数がこれ以上なら最大の量で出す)
	static constexpr int kBreakComboFullCount = 8;
	// 連鎖が一番続いたときに、破片・しぶきの速さに掛ける倍率(連鎖なしは1倍)
	static constexpr float kBreakComboSpeedRateMax = 1.3f;
	// 的を壊したときの破片の数(連鎖なし・一番続いたとき)・速さ・大きさ・寿命
	static constexpr int kBreakShardCountMin = 6;
	static constexpr int kBreakShardCountMax = 14;
	static constexpr float kBreakShardSpeedMin = 3.0f;
	static constexpr float kBreakShardSpeedMax = 7.0f;
	static constexpr float kBreakShardUpSpeed = 3.0f;
	static constexpr float kBreakShardScaleMin = 0.08f;
	static constexpr float kBreakShardScaleMax = 0.16f;
	static constexpr float kBreakShardLifeMin = 0.6f;
	static constexpr float kBreakShardLifeMax = 0.9f;
	static constexpr float kBreakShardSpinMax = 15.0f;
	// 的を壊したときのしぶきの数(連鎖なし・一番続いたとき)・速さ・大きさ・寿命
	static constexpr int kBreakDropletCountMin = 8;
	static constexpr int kBreakDropletCountMax = 24;
	static constexpr float kBreakDropletSpeedMin = 2.0f;
	static constexpr float kBreakDropletSpeedMax = 6.0f;
	static constexpr float kBreakDropletUpSpeed = 2.0f;
	static constexpr float kBreakDropletScaleMin = 0.06f;
	static constexpr float kBreakDropletScaleMax = 0.12f;
	static constexpr float kBreakDropletLifeMin = 0.4f;
	static constexpr float kBreakDropletLifeMax = 0.7f;
	// 閃光の大きさ(連鎖なし・一番続いたとき)・寿命
	static constexpr float kFlashScale = 0.15f;
	static constexpr float kFlashScaleComboMax = 0.3f;
	static constexpr float kFlashLife = 0.12f;
	// 撃ったときなどのしぶきの速さ・横へのばらつき・大きさ・寿命
	static constexpr float kSplashSpeedMin = 3.0f;
	static constexpr float kSplashSpeedMax = 6.0f;
	static constexpr float kSplashSpread = 1.5f;
	static constexpr float kSplashScaleMin = 0.02f;
	static constexpr float kSplashScaleMax = 0.04f;
	static constexpr float kSplashLifeMin = 0.2f;
	static constexpr float kSplashLifeMax = 0.35f;
	// レール走行中のしぶきの後ろ・上への速さ・ばらつき・大きさ・寿命
	static constexpr float kTrailBackSpeed = 3.0f;
	static constexpr float kTrailUpSpeed = 1.5f;
	static constexpr float kTrailSpread = 1.5f;
	static constexpr float kTrailScaleMin = 0.025f;
	static constexpr float kTrailScaleMax = 0.05f;
	static constexpr float kTrailLifeMin = 0.25f;
	static constexpr float kTrailLifeMax = 0.4f;
	// 出発の合図のしぶきの横・上への速さ・大きさ・寿命
	// 上への速さと重力で決まる滞空時間(およそ 0.7〜1.1 秒)より寿命を長くし、落ちて着地するまで消えないようにする
	static constexpr float kBurstHorizontalSpeedMin = 1.0f;
	static constexpr float kBurstHorizontalSpeedMax = 3.0f;
	static constexpr float kBurstUpSpeedMin = 4.0f;
	static constexpr float kBurstUpSpeedMax = 6.5f;
	static constexpr float kBurstScaleMin = 0.035f;
	static constexpr float kBurstScaleMax = 0.065f;
	static constexpr float kBurstLifeMin = 1.8f;
	static constexpr float kBurstLifeMax = 2.2f;
	// やられ演出のしぶきの数・速さ・上への速さ・大きさ・寿命と、閃光の大きさ・寿命
	// 普段のしぶきより大きく速くして、自機が弾けたことがはっきり分かるようにする
	static constexpr int kDefeatDropletCount = 48;
	static constexpr float kDefeatDropletSpeedMin = 3.0f;
	static constexpr float kDefeatDropletSpeedMax = 9.0f;
	static constexpr float kDefeatDropletUpSpeed = 3.0f;
	static constexpr float kDefeatDropletScaleMin = 0.06f;
	static constexpr float kDefeatDropletScaleMax = 0.14f;
	static constexpr float kDefeatDropletLifeMin = 0.8f;
	static constexpr float kDefeatDropletLifeMax = 1.4f;
	static constexpr float kDefeatFlashScale = 0.35f;
	static constexpr float kDefeatFlashLife = 0.25f;
	// ゴールの的を壊したときの破片の数・速さ・上への速さ・大きさ・寿命
	// ゴールの的は普通の的の2.5倍の大きさなので、破片も大きく、遠くまで長く飛ばす
	static constexpr int kGoalBreakShardCount = 24;
	static constexpr float kGoalBreakShardSpeedMin = 5.0f;
	static constexpr float kGoalBreakShardSpeedMax = 12.0f;
	static constexpr float kGoalBreakShardUpSpeed = 4.0f;
	static constexpr float kGoalBreakShardScaleMin = 0.2f;
	static constexpr float kGoalBreakShardScaleMax = 0.4f;
	static constexpr float kGoalBreakShardLifeMin = 1.0f;
	static constexpr float kGoalBreakShardLifeMax = 1.5f;
	// ゴールの的を壊したときのしぶきの数・速さ・上への速さ・大きさ・寿命
	static constexpr int kGoalBreakDropletCount = 40;
	static constexpr float kGoalBreakDropletSpeedMin = 4.0f;
	static constexpr float kGoalBreakDropletSpeedMax = 10.0f;
	static constexpr float kGoalBreakDropletUpSpeed = 3.0f;
	static constexpr float kGoalBreakDropletScaleMin = 0.1f;
	static constexpr float kGoalBreakDropletScaleMax = 0.2f;
	static constexpr float kGoalBreakDropletLifeMin = 0.8f;
	static constexpr float kGoalBreakDropletLifeMax = 1.2f;
	// ゴールの的を壊したときの閃光の大きさ・寿命
	static constexpr float kGoalBreakFlashScale = 0.6f;
	static constexpr float kGoalBreakFlashLife = 0.3f;
	// 雑魚敵を倒したときの破片の数・速さ・上への速さ・大きさ・寿命・回転の速さ
	// 敵は的より大きく体力もあるため、的を壊したとき(連鎖が一番続いたとき)より少し多く大きくする
	static constexpr int kEnemyBreakShardCount = 16;
	static constexpr float kEnemyBreakShardSpeedMin = 4.0f;
	static constexpr float kEnemyBreakShardSpeedMax = 8.0f;
	static constexpr float kEnemyBreakShardUpSpeed = 4.0f;
	static constexpr float kEnemyBreakShardScaleMin = 0.1f;
	static constexpr float kEnemyBreakShardScaleMax = 0.2f;
	static constexpr float kEnemyBreakShardLifeMin = 0.7f;
	static constexpr float kEnemyBreakShardLifeMax = 1.0f;
	static constexpr float kEnemyBreakShardSpinMax = 18.0f;
	// 雑魚敵を倒したときのしぶきの数・速さ・上への速さ・大きさ・寿命
	static constexpr int kEnemyBreakDropletCount = 24;
	static constexpr float kEnemyBreakDropletSpeedMin = 3.0f;
	static constexpr float kEnemyBreakDropletSpeedMax = 7.0f;
	static constexpr float kEnemyBreakDropletUpSpeed = 3.0f;
	static constexpr float kEnemyBreakDropletScaleMin = 0.07f;
	static constexpr float kEnemyBreakDropletScaleMax = 0.14f;
	static constexpr float kEnemyBreakDropletLifeMin = 0.5f;
	static constexpr float kEnemyBreakDropletLifeMax = 0.8f;
	// 雑魚敵を倒したときの閃光の大きさ・寿命
	static constexpr float kEnemyBreakFlashScale = 0.4f;
	static constexpr float kEnemyBreakFlashLife = 0.18f;
	// 鍵の的からレールへ飛ぶ光の粒の数・着くまでの時間(一番早い粒・一番遅い粒)・出す位置のばらつき・大きさ
	// 着くまでの時間を粒ごとに少しずつずらし、的からレールへ光が流れる筋に見せる
	static constexpr int kRailUnlockStreakCount = 20;
	static constexpr float kRailUnlockStreakLifeMin = 0.25f;
	static constexpr float kRailUnlockStreakLifeMax = 0.6f;
	static constexpr float kRailUnlockStreakSpread = 0.25f;
	static constexpr float kRailUnlockStreakScaleMin = 0.08f;
	static constexpr float kRailUnlockStreakScaleMax = 0.14f;
	// 壁の破片のうち、1つおきに暗くする割合(同じ色だけだと破片の重なりが見分けにくいため、明るさを2段階にする)
	static constexpr float kBarrierShardShadeRate = 0.65f;
	// 壁の破片の明るさを変える間隔(この数ごとに1つ暗くする)
	static constexpr int kBarrierShardShadeInterval = 2;
	// 火花の数・出す範囲の半径・速さの最大値・大きさ・寿命・重力加速度・空気抵抗の強さ(ParticleManager で出していたときと同じ値)
	static constexpr int kSparkEmitCount = 20;
	static constexpr float kSparkRadius = 0.1f;
	static constexpr float kSparkSpeed = 8.0f;
	static constexpr float kSparkScale = 0.25f;
	static constexpr float kSparkLife = 0.45f;
	static constexpr float kSparkGravity = 15.0f;
	static constexpr float kSparkDrag = 3.0f;
	// 火花は出た瞬間から寿命が尽きるまで、少しずつ小さくする
	static constexpr float kSparkShrinkStartRate = 0.0f;
	// 体力のある相手に当たったときのしぶきの数・速さ・横へのばらつき・大きさ・寿命
	// ゴールの的やボスには何発も続けて当てるため、1発分は少なめにし、当て続けるとインクが飛び散り続けて見えるようにする
	static constexpr int kHitSplashCount = 6;
	static constexpr float kHitSplashSpeedMin = 2.0f;
	static constexpr float kHitSplashSpeedMax = 5.0f;
	static constexpr float kHitSplashSpread = 2.0f;
	static constexpr float kHitSplashScaleMin = 0.06f;
	static constexpr float kHitSplashScaleMax = 0.1f;
	static constexpr float kHitSplashLifeMin = 0.3f;
	static constexpr float kHitSplashLifeMax = 0.5f;
	// ボスの予備動作の光の粒の、1回に出す数・出す距離(体の半径の何倍か)・大きさ
	static constexpr int kChargeEmitCount = 2;
	static constexpr float kChargeSpawnDistanceRateMin = 1.8f;
	static constexpr float kChargeSpawnDistanceRateMax = 2.6f;
	static constexpr float kChargeScaleMin = 0.08f;
	static constexpr float kChargeScaleMax = 0.14f;
	// 光の粒の寿命の上限(撃つまでの時間が長いときも、遠くからゆっくり来ないようにする)と、
	// これより撃つまでの時間が短いときは出さない(体へ届く前に撃ってしまい、すぐ消えて見えるため)
	static constexpr float kChargeMaxLife = 0.4f;
	static constexpr float kChargeMinLife = 0.05f;
	// 光の粒を飛ぶ向きへ伸ばす割合(速さ1あたり)と上限・寿命のこの割合を過ぎたら小さくなり、体に吸い込まれて見えるようにする
	static constexpr float kChargeStretchPerSpeed = 0.15f;
	// 敵に力が付いたときの、吸い込まれる光の粒の数・出す距離・吸い込まれて消える距離(体の中心から)・大きさ・寿命
	static constexpr int kPowerUpChargeCount = 24;
	static constexpr float kPowerUpChargeDistanceMin = 1.5f;
	static constexpr float kPowerUpChargeDistanceMax = 2.5f;
	static constexpr float kPowerUpChargeArriveDistance = 0.3f;
	static constexpr float kPowerUpChargeScaleMin = 0.1f;
	static constexpr float kPowerUpChargeScaleMax = 0.18f;
	static constexpr float kPowerUpChargeLife = 0.4f;
	// 敵に力が付いたときの閃光の大きさ・寿命
	static constexpr float kPowerUpFlashScale = 0.8f;
	static constexpr float kPowerUpFlashLife = 0.35f;
	// 敵に力が付いたときの、上へ噴き上がるしぶきの数・横へのばらつき・上への速さ・大きさ・寿命
	static constexpr int kPowerUpFountainCount = 16;
	static constexpr float kPowerUpFountainSpread = 2.0f;
	static constexpr float kPowerUpFountainUpSpeedMin = 4.0f;
	static constexpr float kPowerUpFountainUpSpeedMax = 7.0f;
	static constexpr float kPowerUpFountainScaleMin = 0.08f;
	static constexpr float kPowerUpFountainScaleMax = 0.14f;
	static constexpr float kPowerUpFountainLifeMin = 0.6f;
	static constexpr float kPowerUpFountainLifeMax = 0.9f;
	static constexpr float kChargeMaxStretch = 4.0f;
	static constexpr float kChargeShrinkStartRate = 0.7f;
	// 着地のしぶきの数・横への速さ・上への速さ・大きさ・寿命
	// レールの上では跳ねるたびに出るため、数は少なめ・寿命は短めにして、うるさくならないようにする
	static constexpr int kLandingRingCount = 12;
	static constexpr float kLandingRingHorizontalSpeedMin = 2.5f;
	static constexpr float kLandingRingHorizontalSpeedMax = 3.5f;
	static constexpr float kLandingRingUpSpeedMin = 1.0f;
	static constexpr float kLandingRingUpSpeedMax = 1.6f;
	static constexpr float kLandingRingScaleMin = 0.03f;
	static constexpr float kLandingRingScaleMax = 0.05f;
	static constexpr float kLandingRingLifeMin = 0.3f;
	static constexpr float kLandingRingLifeMax = 0.45f;
	// レールが伸びている先端のしぶきの1フレームあたりの数・上への速さ・ばらつき・大きさ・寿命
	// 遠くのレールでも見えるよう、レール走行中のしぶきより大きくする
	static constexpr int kRailGrowSplashCount = 2;
	static constexpr float kRailGrowUpSpeed = 2.5f;
	static constexpr float kRailGrowSpread = 2.0f;
	static constexpr float kRailGrowScaleMin = 0.06f;
	static constexpr float kRailGrowScaleMax = 0.1f;
	static constexpr float kRailGrowLifeMin = 0.35f;
	static constexpr float kRailGrowLifeMax = 0.55f;
	// 弾の軌跡の粒のばらつき・大きさ・寿命(弾の数だけ出続けるため、小さく短くして画面の邪魔にならないようにする)
	static constexpr float kBulletTrailSpread = 0.4f;
	static constexpr float kBulletTrailScaleMin = 0.02f;
	static constexpr float kBulletTrailScaleMax = 0.035f;
	static constexpr float kBulletTrailLifeMin = 0.15f;
	static constexpr float kBulletTrailLifeMax = 0.25f;
	// しぶきが面に着いたときに塗るインクの半径(しぶきの大きさに対する倍率)
	// しぶきは画面の邪魔にならないよう小さめにし、その分倍率を上げて、台に残る跡は見える大きさにする
	static constexpr float kLandingInkRadiusRate = 6.0f;
};
