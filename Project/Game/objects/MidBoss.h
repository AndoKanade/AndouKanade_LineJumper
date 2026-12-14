#pragma once

#include "MyMath.h"
#include "Model.h"
#include "EnemyBulletPool.h"
#include "HitPunch.h"
#include <memory>

// 前方宣言
class Obj3D;
class Obj3dCommon;
class RailEditor;
class PlayerBulletManager;
class InkEffectManager;

/// <summary>
/// ステージ3の中ボス
/// プレイヤーがゴールのレールに乗ると現れ、ゴールの的と同じくプレイヤーより決まった距離だけ先をレールに沿って飛び、逃げながら後ろへ弾を撃ってくる。
/// 攻撃は最後のステージのボスの1形態目と同じく、先読みの連射 → 扇状の弾 → 追尾弾 の順で、撃つ前に予備動作をする。
/// レールの終点でプレイヤーが止まった後も、終点の先に浮かんだまま撃ち続ける。体力を0にするとステージクリアになる。
/// 数値は GlobalVariables のグループ「MidBoss」の調整項目で変えられる。
/// </summary>
class MidBoss{
public:
	MidBoss();
	~MidBoss();

	/// <summary>
	/// 初期化処理(モデルと弾の生成、調整項目のGlobalVariablesへの登録)
	/// </summary>
	/// <param name="objCommon">3Dオブジェクト共通設定</param>
	void Initialize(Obj3dCommon* objCommon);

	// 弾が当たったときの火花・予備動作の光の粒・撃った弾の軌跡を出す演出を設定する(設定しなければ出さない)
	void SetInkEffect(InkEffectManager* inkEffect){
		inkEffect_ = inkEffect;
		bulletPool_.SetInkEffect(inkEffect);
	}

	// 現れる前の状態(体力満タン・非表示・弾なし)に戻す
	void Reset();

	/// <summary>
	/// 先を飛ぶ位置・向き・攻撃の更新と、プレイヤーの弾との当たり判定
	/// </summary>
	/// <param name="isMidBossStage">中ボスのいるステージ(ステージ3)か。違うステージでは何もせず、描画もしない</param>
	/// <param name="railEditor">プレイヤーが進んでいるレール</param>
	/// <param name="playerRailT">プレイヤーのレールの進行度</param>
	/// <param name="isOnGoalRail">プレイヤーがゴールのレールに乗っているか(乗ったら現れ、乗っている間だけ先を飛び、攻撃する)</param>
	/// <param name="playerPosition">プレイヤーの座標(正面を向けるのと、弾を撃つ先を決めるのに使う)</param>
	/// <param name="bullets">当たり判定を行うプレイヤーの弾</param>
	/// <param name="canBeHit">弾が当たるか(プレイ可能な間だけ true)</param>
	/// <param name="deltaTime">経過時間(秒)。0を渡すと揺れ・弾・攻撃を止める</param>
	void Update(bool isMidBossStage,const RailEditor* railEditor,float playerRailT,bool isOnGoalRail,const Vector3& playerPosition,PlayerBulletManager& bullets,bool canBeHit,float deltaTime);

	/// <summary>
	/// レティクルの方向が当たり判定の球を通っているかを調べる
	/// 弾を中ボスへ向けて撃つのと、レティクルの中心を赤くするのに使う
	/// </summary>
	/// <param name="cameraPosition">カメラの位置</param>
	/// <param name="cameraForward">カメラの前方ベクトル(正規化済み。画面中央のレティクルの方向)</param>
	/// <param name="minDistance">カメラの前方ベクトルに沿った距離の下限(これより手前にあるときは狙えていないものとする)</param>
	/// <param name="outDistance">カメラから中ボスの手前の面までの、前方ベクトルに沿った距離</param>
	/// <returns>狙えているときtrue</returns>
	bool FindAimed(const Vector3& cameraPosition,const Vector3& cameraForward,float minDistance,float& outDistance) const;

	/// <summary>
	/// 中ボスの弾とプレイヤーの当たり判定(当たった弾は消える)
	/// </summary>
	/// <param name="playerSphere">プレイヤーのワールド座標系の境界球</param>
	/// <returns>命中した弾のダメージ(同時に複数当たったときは一番大きいもの。当たっていなければ 0)</returns>
	float CheckHitToPlayer(const Model::BoundingSphere& playerSphere);

	/// <summary>
	/// サブウェポン(Q)の弾が着いたときに体力を減らす(倒れたかは次の Update() で調べる。現れていないとき・倒された後は何もしない)
	/// </summary>
	/// <param name="damage">減らす体力</param>
	/// <param name="hitDirection">弾が来た向き(正規化済み。火花としぶきをこちら側の体の表面から出す)</param>
	void TakeHit(int damage,const Vector3& hitDirection);

	// 中ボスのいるステージで、現れていて、まだ消えていないときに本体を描画し、撃った弾を描画する
	void Draw();

	// ゴールのレールに乗って現れたかどうか(現れた瞬間に「撃ちまくれ!!!」を出すのに使う)
	bool IsAppeared() const{ return isAppeared_; }
	// 中ボスのいるステージで、現れていて、まだ倒されていないか(当たり判定・狙い・体力ゲージの対象になるか)
	bool IsActive() const{ return isMidBossStage_ && isAppeared_ && !isDefeated_; }
	// 体力が0になって倒されたかどうか
	bool IsDefeated() const{ return isDefeated_; }
	// 現在の座標(体の中心)を取得(倒したときの破片・枠の力が付いたときの演出の発生位置に使う)
	const Vector3& GetPosition() const{ return position_; }
	// 現在の体力と、体力の最大値を取得(体力の表示に使う)
	int GetHp() const{ return hp_; }
	int GetMaxHp() const{ return maxHp_; }

private:
	// 攻撃の種類(1回の攻撃を終えるたびに次の種類へ切り替える。最後のステージのボスの1形態目と同じ)
	enum class AttackType{
		Burst,  // 先読みの連射: プレイヤーが進む先を狙った弾を、短い間隔で続けて撃つ
		Fan,    // 扇状の弾: プレイヤーが進む先を中心に、左右へ角度をつけた弾を同時に撃つ
		Homing, // 追尾弾: 発射後もプレイヤーの方へ少しずつ向きを変え続ける、遅い弾を撃つ
	};

	/// <summary>
	/// プレイヤーの進行度から、レールに沿って先を飛ぶ距離だけ先の位置と、そこでの進行方向を求める
	/// レールの終点を越える分は、終点の進行方向へまっすぐ伸ばす(プレイヤーが終点で止まっても、中ボスは先に離れたままにする)
	/// </summary>
	/// <param name="railEditor">プレイヤーが進んでいるレール</param>
	/// <param name="playerRailT">プレイヤーのレールの進行度</param>
	/// <param name="outForward">求めた位置での進行方向</param>
	/// <returns>レールの上の、先を飛ぶ距離だけ先の位置(高さ・揺れを足す前)</returns>
	Vector3 ComputeAheadPosition(const RailEditor* railEditor,float playerRailT,Vector3& outForward) const;
	// 撃った弾を消して、攻撃を最初の待ち時間からやり直す
	void ResetAttack();
	// 当たり判定に使う、体の球をワールド座標系に置いた球を取得
	Model::BoundingSphere GetHitSphere() const;
	// プレイヤーの水平方向の速さを、前のフレームからの移動量で求める(先読みに使う)
	void UpdatePlayerVelocity(const Vector3& playerPosition,float deltaTime);
	// 攻撃の待ち時間を進め、時間が来たら今の種類の攻撃を撃つ
	void UpdateAttack(const Vector3& playerPosition,bool canAttack,float deltaTime);
	// 速さbulletSpeedの弾が届くころにプレイヤーがいる位置(先読みした狙う点)を求める
	Vector3 ComputeLeadTarget(const Vector3& playerPosition,float bulletSpeed) const;
	// 体の表面から、狙う点へ向かう向きを左右にyawOffset(ラジアン)だけずらして、ダメージdamageの弾を1発撃つ
	void FireToward(const Vector3& target,float yawOffset,float speed,bool isHoming,float damage);

	// 描画用の3Dオブジェクト
	std::unique_ptr<Obj3D> obj_;
	// 弾が当たったときの火花を出す演出(GameScene が持つものを借りる)
	InkEffectManager* inkEffect_ = nullptr;
	// 使い回す弾(移動・追尾・寿命・当たり判定・描画を任せる。雑魚敵・ボスと共用のクラス)
	EnemyBulletPool bulletPool_;

	// 現在の座標(体の中心)
	Vector3 position_ = {0.0f, 0.0f, 0.0f};
	// 表示スケール(Update()で調整項目から読む。当たり判定の球にも使う)
	float scale_ = kDefaultScale;
	// 体力の最大値(Reset()で調整項目から読み直す)と、現在の体力
	int maxHp_ = kDefaultMaxHp;
	int hp_ = kDefaultMaxHp;
	// 中ボスのいるステージか(Update()で受け取る)
	bool isMidBossStage_ = false;
	// プレイヤーがゴールのレールに乗って、現れたかどうか
	bool isAppeared_ = false;
	// 体力が0になって倒されたかどうか
	bool isDefeated_ = false;
	// 現れてからの経過時間(秒。左右・上下の揺れに使う)
	float swayTimer_ = 0.0f;

	// 今の攻撃の種類(kAttackOrderの何番目かを指す)
	size_t attackIndex_ = 0;
	// 次に撃つまでの残り時間(秒)
	float attackTimer_ = 0.0f;
	// 連射の途中で、まだ撃っていない残りの弾数(0なら連射の途中ではない)
	int burstShotsLeft_ = 0;
	// 前のフレームのプレイヤーの座標と、そこから求めた水平方向の速さ(1秒あたりの移動量)
	Vector3 previousPlayerPosition_ = {0.0f, 0.0f, 0.0f};
	Vector3 playerVelocity_ = {0.0f, 0.0f, 0.0f};
	// 前のフレームのプレイヤーの座標を覚えているか(覚える前は速さを求められない)
	bool hasPreviousPlayerPosition_ = false;
	// 弾を撃つ前の予備動作の進み具合(0: していない 〜 1: 撃つ直前。体をふくらませて白く光らせるのに使う)
	float telegraphRate_ = 0.0f;
	// 予備動作の光の粒を、前に出してからの経過時間(秒。kChargeEmitInterval ごとに出す)
	float chargeEmitTimer_ = 0.0f;
	// 弾が当たったときに体を一瞬つぶして戻す変形(見た目だけで、当たり判定の大きさは変えない)
	HitPunch hitPunch_;

	// 調整項目の初期値(保存済みJSONがあればそちらが優先される)
	// 体力の最大値(ゴールの的(12)よりずっと多く、最後のステージのボスの1形態目(120)の半分)
	static constexpr int kDefaultMaxHp = 60;
	// プレイヤーより先を飛ぶ距離(レールに沿った距離。ゴールの的と同じにする)
	// プレイヤーの弾がまっすぐ飛ぶのは手元から 10 までのため、これ以上離すとレールが上っているところで体の表面まで届かなくなる
	static constexpr float kDefaultAheadDistance = 10.0f;
	// レールからの高さ(戦っている間に出る枠(レールから高さ 1.6・上下の幅 1.1)より上に浮かべ、中ボスを狙った弾が枠に当たりにくくする)
	// 高くするほど手元から体までが遠くなり弾が届かなくなるため、先を飛ぶ距離と合わせて、手元から体の表面までがおよそ 10 に収まる高さにする
	static constexpr float kDefaultHeight = 3.5f;
	// 表示スケール(モデルの体の半径は1のため、そのまま体の半径になる。最後のステージのボス(3)より小さくする)
	static constexpr float kDefaultScale = 1.6f;
	// 1回の攻撃を終えてから、次の攻撃を撃つまでの時間(秒。最後のステージのボスの1形態目(1.6)より少し長くする)
	static constexpr float kDefaultAttackInterval = 1.8f;
	// 先読みの連射・扇状の弾の速さ(1秒あたりの移動量。プレイヤーが向かってくる分だけ近づくのが速いため、ボス(16)より遅くする)
	static constexpr float kDefaultBulletSpeed = 12.0f;
	// 先読みの連射で続けて撃つ弾数と、その間隔(秒)
	static constexpr int kDefaultBurstCount = 3;
	static constexpr float kDefaultBurstInterval = 0.25f;
	// 扇状の弾で同時に撃つ弾数と、隣の弾との間につける角度(ラジアン、約7度)
	static constexpr int kDefaultFanCount = 5;
	static constexpr float kDefaultFanAngle = 0.12f;
	// 追尾弾の速さと、1秒あたりにプレイヤー方向へ向きを補正する割合(避けられる余地を残すため、ほかの弾より遅くする)
	static constexpr float kDefaultHomingSpeed = 8.0f;
	static constexpr float kDefaultHomingTurnRate = 1.2f;
	// 先読みの強さ(1でプレイヤーがそのまま進んだときに当たる位置、0で撃った瞬間の位置を狙う)
	static constexpr float kDefaultLeadRate = 1.0f;
	// 先読みの連射・扇状の弾の1発のダメージと、追尾弾のダメージ(プレイヤーの体力の最大値は100。ボスより少し弱くする)
	static constexpr float kDefaultBulletDamage = 25.0f;
	static constexpr float kDefaultHomingDamage = 35.0f;
	// 弾を撃つ前の予備動作の時間(秒。攻撃の間隔のうち、最後のこの時間だけ体をふくらませて白く光らせ、撃つタイミングを見せる)
	static constexpr float kDefaultTelegraphTime = 0.7f;

	// 先を飛ぶ位置をレールに沿って求めるときに、1回で進める距離(長い距離を一度に進めると曲がったところでずれるため、細かく分けて進める)
	static constexpr float kAheadStepDistance = 1.0f;
	// 1回で進めた距離がこれより短いときは、それ以上進めないものとして打ち切る(進めずに同じ場所を回り続けないようにする)
	static constexpr float kMinAheadStepLength = 1e-4f;
	// レールの終端の進行度
	static constexpr float kRailEndT = 1.0f;
	// 左右の揺れの幅と速さ(1秒あたりに進む角度、ラジアン。ゴールの的より大きくゆっくり揺らし、逃げ回っているように見せる)
	static constexpr float kSwaySideAmplitude = 2.5f;
	static constexpr float kSwaySideSpeed = 0.9f;
	// 上下の揺れの幅と速さ(左右と違う速さにして、同じ動きの繰り返しに見えにくくする)
	static constexpr float kSwayUpAmplitude = 0.6f;
	static constexpr float kSwayUpSpeed = 1.7f;

	// 予備動作で、撃つ直前に体をふくらませる量(表示スケールに対する割合)と、体の色を寄せる先の色・寄せる割合の上限
	static constexpr float kTelegraphScaleRate = 0.18f;
	static constexpr Vector4 kTelegraphColor = {1.0f, 1.0f, 1.0f, 1.0f};
	static constexpr float kTelegraphColorRate = 0.8f;
	// 予備動作の間に、周りから体へ吸い込まれる光の粒を出す間隔(秒)
	static constexpr float kChargeEmitInterval = 0.03f;
	// 体力が満タンのときと、残りわずかのときの色(最後のステージのボスの黄色・紫と見分けられるよう緑にする。残りわずかの色はボスと同じ赤)
	static constexpr Vector4 kFullHpColor = {0.35f, 0.95f, 0.55f, 1.0f};
	static constexpr Vector4 kLowHpColor = {1.0f, 0.2f, 0.25f, 1.0f};

	// モデルの体の球の半径(tools/generate_boss_assets.py の BODY_RADIUS と合わせる。当たり判定に使う)
	static constexpr float kModelBodyRadius = 1.0f;
	// 体力の最大値として設定できる下限(0以下にすると現れた瞬間に倒れてしまうため)
	static constexpr int kMinMaxHp = 1;
	// 表示スケールとして設定できる下限(0以下にすると見えず、当たらなくなるため)
	static constexpr float kMinScale = 0.1f;
	// プレイヤーと中ボスが重なっているとみなす距離(向きが定まらないため正面を向け直さない・弾を撃たない)
	static constexpr float kMinFaceDistance = 0.001f;
	// 上方向(揺れ・高さの基準と、当たったときのしぶきを跳ねさせる向きが定まらないときに使う)
	static constexpr Vector3 kWorldUp = {0.0f, 1.0f, 0.0f};

	// 攻撃を切り替える順番の要素数と、その順番(末尾まで来たら先頭へ戻る)
	static constexpr size_t kAttackOrderCount = 3;
	static constexpr AttackType kAttackOrder[kAttackOrderCount] = {
		AttackType::Burst,
		AttackType::Fan,
		AttackType::Homing
	};
	// 同時に存在できる弾の最大数(1回りの攻撃で 3 + 5 + 1 発。寿命の間に次の回りの弾が重なっても足りる数にする)
	static constexpr size_t kMaxBulletCount = 32;
	// 弾の表示スケール(ボスと同じ大きさにして、先を飛ぶ中ボスから撃たれた弾が見えるようにする)
	static constexpr float kBulletScale = 0.35f;
	// 弾が消滅するまでの生存時間(秒)
	static constexpr float kBulletLifeTime = 4.0f;
	// 弾の色(敵のインクのピンク)
	static constexpr Vector4 kBulletColor = {1.0f, 0.25f, 0.55f, 1.0f};
	// 弾数・弾の速さとして設定できる下限(0以下にすると撃てない・届くまでの時間を求められないため)
	static constexpr int kMinShotCount = 1;
	static constexpr float kMinBulletSpeed = 0.1f;
	// 弾を狙う高さを、プレイヤーの足元より上へずらす量(足元ではなく体の真ん中を狙う)
	static constexpr float kPlayerAimHeight = 0.3f;
	// プレイヤーの速さとして扱う上限(1秒あたりの移動量。やり直しなどで位置が飛んだフレームは、これを超えるため速さ0として扱う)
	static constexpr float kMaxTrackedPlayerSpeed = 40.0f;
};
