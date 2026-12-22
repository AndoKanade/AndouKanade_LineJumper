#pragma once

#include "MyMath.h"
#include "Model.h"
#include <memory>
#include <vector>

// 前方宣言
namespace Engine{
	class Obj3dCommon;
}
class Enemy;
class EnemyEditor;
class PlayerBulletManager;
class InkEffectManager;

/// <summary>
/// 雑魚敵の管理
/// 配置エディター(EnemyEditor)の内容を敵のリストに反映し、更新・当たり判定・描画をまとめて行う。
/// </summary>
class EnemyManager{
public:
	EnemyManager();
	~EnemyManager();

	/// <summary>
	/// 初期化処理
	/// 配置エディターを生成し、全ステージの保存済みの配置を読み込む
	/// </summary>
	/// <param name="objCommon">3Dオブジェクト共通設定</param>
	void Initialize(Engine::Obj3dCommon* objCommon,int initialStageIndex);

	// 弾が当たったときの火花と、敵が撃った弾の軌跡を出す演出を設定する(設定しなければ出さない)
	void SetInkEffect(InkEffectManager* inkEffect);

	// 配置エディターの更新と、編集結果(追加・削除・ドラッグ移動・パラメータ変更)の敵リストへの反映
	void UpdateEditor();

	// 編集・プレイするステージを切り替え、敵のリストを切り替えた先のステージの配置にして、すべて初期状態に戻す
	void SetStageIndex(int stageIndex);

	/// <summary>
	/// 全ての敵の更新(往復移動・プレイヤー検知・発射)
	/// </summary>
	/// <param name="playerPosition">プレイヤーのワールド座標</param>
	/// <param name="deltaTime">経過時間(秒)。0を渡すと移動せず表示更新のみ行う</param>
	void Update(const Engine::Vector3& playerPosition,float deltaTime);

	/// <summary>
	/// 全ての敵の弾とプレイヤーの当たり判定を行い、命中した弾を消滅させる
	/// </summary>
	/// <param name="playerSphere">プレイヤーのモデルから求めたワールド座標系の境界球</param>
	/// <returns>このフレームでプレイヤーに命中した弾の合計数</returns>
	int CheckHitToPlayer(const Engine::Model::BoundingSphere& playerSphere);

	// プレイヤーの弾と敵本体の当たり判定(当たった敵の体力を減らし、倒したら壊れる演出を出す)
	void CheckHitByBullets(PlayerBulletManager& bullets);

	// 前に呼んでから、敵を倒したか(1回読むと消える。倒した瞬間の画面の揺れ・ヒットマーカーに使う)
	bool ConsumeDefeated();

	// 敵の数を取得(サブウェポンで狙う敵を番号で選ぶのに使う)
	int GetEnemyCount() const{ return static_cast<int>(enemies_.size()); }
	// 指定した番号の敵が生きているか(範囲外の番号は false)
	bool IsEnemyAlive(int index) const;
	// 指定した番号の敵の当たり判定の球の中心を取得(範囲外の番号は原点)
	Engine::Vector3 GetEnemyCenter(int index) const;

	/// <summary>
	/// 指定した番号の敵の体力を減らし、当たったところに火花を出す(サブウェポンの弾が着いたときに使う)
	/// </summary>
	/// <param name="index">敵の番号</param>
	/// <param name="damage">減らす体力の量</param>
	/// <returns>生きている敵に当たったときtrue(範囲外の番号・倒されていた敵はfalse)</returns>
	bool DamageEnemy(int index,int damage);

	/// <summary>
	/// レティクルの方向(カメラの前方へ伸ばした線)が当たり判定の球を通る敵のうち、カメラに一番近いものを探す
	/// 弾をその敵の中心へ向けて撃ち、レティクルを敵に重ねたときは狙った敵へ飛ぶようにするのに使う
	/// </summary>
	/// <param name="cameraPosition">カメラの位置</param>
	/// <param name="cameraForward">カメラの前方ベクトル(正規化済み。画面中央のレティクルの方向)</param>
	/// <param name="minDistance">探す敵の、カメラからの前方ベクトルに沿った距離の下限(これより手前の敵は無視する)</param>
	/// <param name="outPosition">見つかった敵の当たり判定の球の中心</param>
	/// <param name="outDistance">カメラから見つかった敵までの、前方ベクトルに沿った距離</param>
	/// <returns>狙えている敵がいるときtrue</returns>
	bool FindAimedEnemy(const Engine::Vector3& cameraPosition,const Engine::Vector3& cameraForward,float minDistance,Engine::Vector3& outPosition,float& outDistance) const;

	/// <summary>
	/// 全ての敵に、枠の力が付いているかを設定する(付いている間は体をその枠の色で点滅させる)
	/// </summary>
	/// <param name="hasPower">敵に枠の力が付いているか</param>
	/// <param name="powerColor">付いている枠の色</param>
	void SetPowerColor(bool hasPower,const Engine::Vector4& powerColor);

	/// <summary>
	/// 生きている敵それぞれに、枠の力が付いた瞬間の演出(吸い込まれる光の粒・閃光・噴き上がるしぶき)を出す
	/// </summary>
	/// <param name="powerColor">敵に付いた枠の色</param>
	/// <returns>演出を出した(生きている)敵の数</returns>
	int EmitPowerUpEffects(const Engine::Vector4& powerColor);

	/// <summary>
	/// レティクルの方向(カメラの前方ベクトル)から決めた角度の内側にいる敵のうち、レティクルに一番近いものを探す(エイム補正で照準を寄せる相手に使う)
	/// </summary>
	/// <param name="cameraPosition">カメラの位置</param>
	/// <param name="cameraForward">カメラの前方ベクトル(正規化済み)</param>
	/// <param name="maxAngle">探す角度(ラジアン。前方ベクトルとのなす角がこれ以下の敵を探す)</param>
	/// <param name="maxDistance">探す距離(カメラからこれより遠い敵は探さない)</param>
	/// <param name="outPosition">見つかった敵の当たり判定の球の中心</param>
	/// <returns>見つかったときtrue</returns>
	bool FindAimAssistTarget(const Engine::Vector3& cameraPosition,const Engine::Vector3& cameraForward,float maxAngle,float maxDistance,Engine::Vector3& outPosition) const;

	// 全ての敵を初期状態(体力満タン)に戻す
	void Reset();

	// 全ての敵を描画する(撃破済みのときはEnemy側で描画をスキップする)
	void Draw();

#ifdef USE_IMGUI
	// 敵の状態(生存数・弾の数・体ごとの体力)をデバッグ表示する
	void ShowDebugInfo() const;
#endif

private:
	// 配置エディターの内容を敵のリストに反映する
	void SyncFromEditor();

	/// <summary>
	/// 敵の体力を減らし、当たったところに火花を出す。倒したときは壊れる演出を出し、倒したことを覚えておく
	/// (メインの弾が当たったときと、サブウェポンの弾が着いたときで同じ見せ方にする)
	/// </summary>
	/// <param name="enemy">当たった敵(生きているもの)</param>
	/// <param name="damage">減らす体力の量</param>
	void ApplyDamage(Enemy& enemy,int damage);

	Engine::Obj3dCommon* objCommon_ = nullptr;
	// 弾が当たったときの火花を出す演出(GameScene が持つものを借りる)
	InkEffectManager* inkEffect_ = nullptr;

	// 敵の配置エディター(敵の座標・往復方向・体力はこちらが保持し、こちらは毎フレーム同期する)
	std::unique_ptr<EnemyEditor> editor_;

	// 雑魚敵(固定パターンで往復移動し、プレイヤーを検知すると向きを変える)
	std::vector<std::unique_ptr<Enemy>> enemies_;

	// ConsumeDefeated() で読まれるまでに、敵を倒したか
	bool hasDefeatedEnemy_ = false;
};
