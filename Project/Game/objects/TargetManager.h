#pragma once

#include "MyMath.h"
#include <memory>
#include <string>
#include <vector>

// 前方宣言
namespace Engine{
	class Obj3D;
	class Obj3dCommon;
	class Model;
}
class TargetEditor;
class PlayerBulletManager;

/// <summary>
/// 的の管理
/// 配置エディター(TargetEditor)の内容を的のリストに反映し、照準判定・弾との当たり判定・描画を行う。
/// Play中は、カメラから決めた距離まで近づいた的を、0 から弾むように大きくして現れさせる(それまでは描かず、狙えず、当たらない)。
/// 狙えたときの拡大は、ばねで大きさを追わせて、弾むように大きくなり、外れたら戻るようにする(当たり判定の大きさは今までどおり)。
/// </summary>
class TargetManager{
public:
	TargetManager();
	~TargetManager();

	/// <summary>
	/// 初期化処理
	/// 配置エディターを生成し、全ステージの保存済みの配置を読み込む
	/// </summary>
	/// <param name="objCommon">3Dオブジェクト共通設定</param>
	/// <param name="paramGroup">調整項目を登録するGlobalVariablesのグループ名</param>
	void Initialize(Engine::Obj3dCommon* objCommon,const std::string& paramGroup,int initialStageIndex);

	// 配置エディターの更新と、編集結果(追加・削除・ドラッグ移動)の的リストへの反映
	void UpdateEditor();

	// 編集・プレイするステージを切り替え、的のリストを切り替えた先のステージの配置にして、すべて生存状態に戻す
	void SetStageIndex(int stageIndex);

	// 配置エディターで「Focus」が押されていれば、選択中の的の位置を返す(1回読むと消える)
	bool ConsumeFocusRequest(Engine::Vector3& outPosition);

	/// <summary>
	/// 照準判定・弾との当たり判定・描画用の行列更新
	/// レティクルで狙えていて、弾の届く距離(手元から弾の射程以内)にある的だけを、狙えている的として大きくする
	/// </summary>
	/// <param name="cameraPosition">カメラの位置</param>
	/// <param name="cameraForward">カメラの前方ベクトル(画面中央のレティクルの方向)</param>
	/// <param name="muzzlePosition">プレイヤーの弾を撃ち出す位置(手元。弾の届く距離を測るのに使う)</param>
	/// <param name="bullets">当たり判定を行うプレイヤーの弾(弾の射程もここから読む)</param>
	/// <param name="deltaTime">経過時間(秒。鍵の的を脈打たせるのに使う)</param>
	/// <returns>いずれかの的を、弾の届く距離でレティクルで狙えているときtrue</returns>
	bool Update(const Engine::Vector3& cameraPosition,const Engine::Vector3& cameraForward,const Engine::Vector3& muzzlePosition,PlayerBulletManager& bullets,float deltaTime);

	// 直前の Update() で鍵の的を壊したか(鍵の的の案内・目印を消すのに使う)
	bool HasDestroyedKeyTarget() const{ return hasDestroyedKeyTarget_; }

	// 鍵の的を壊して出たレール(壊れた鍵の的の座標と、出たレールの番号)
	struct UnlockedRail{
		Engine::Vector3 targetPosition;
		int railIndex = -1;
	};
	// 直前の Update() と、その後の DestroyTarget() で壊れた鍵の的と、出たレールの一覧を取得(鍵の的からレールへ光の筋を飛ばすのに使う)
	const std::vector<UnlockedRail>& GetUnlockedRails() const{ return unlockedRails_; }

	/// <summary>
	/// 生きている鍵の的のうち、指定した位置に一番近いものを探す(鍵の的の目印・案内を出すのに使う)
	/// </summary>
	/// <param name="position">探す基準の位置(プレイヤーの位置)</param>
	/// <param name="maxDistance">探す最大の距離</param>
	/// <param name="outPosition">見つかった鍵の的の中心</param>
	/// <returns>見つかったら true</returns>
	bool FindNearestKeyTarget(const Engine::Vector3& position,float maxDistance,Engine::Vector3& outPosition) const;

	/// <summary>
	/// レティクルで狙えている(レティクルの中心が赤くなる)的のうち、カメラに一番近いものを探す
	/// 弾をその的の中心へ向けて撃ち、レティクルが赤いときは狙った的へ飛ぶようにするのに使う
	/// </summary>
	/// <param name="cameraPosition">カメラの位置</param>
	/// <param name="cameraForward">カメラの前方ベクトル(正規化済み。画面中央のレティクルの方向)</param>
	/// <param name="minDistance">探す的の、カメラからの前方ベクトルに沿った距離の下限(これより手前の的は無視する)</param>
	/// <param name="outPosition">見つかった的の中心の座標</param>
	/// <param name="outDistance">カメラから見つかった的までの、前方ベクトルに沿った距離</param>
	/// <returns>狙えている的があるときtrue</returns>
	bool FindAimedTarget(const Engine::Vector3& cameraPosition,const Engine::Vector3& cameraForward,float minDistance,Engine::Vector3& outPosition,float& outDistance) const;

	// 指定した的が生きていて、近づいて現れているか(範囲外の番号は false。サブウェポンの狙う的を選ぶのに使う)
	bool IsTargetShootable(int index) const;
	// 指定した的が、壊すとレールが出る鍵の的か(範囲内の番号を渡す)
	bool IsKeyTarget(int index) const{ return targets_[index].unlockRailIndex >= 0; }
	// 指定した的の中心の座標を取得(範囲内の番号を渡す)
	const Engine::Vector3& GetTargetPosition(int index) const{ return targets_[index].position; }
	// 指定した的の、見た目が一番大きくなったとき(狙えている・鍵の的が脈打って一番ふくらんだとき)の当たり判定の半径(範囲内の番号を渡す)
	// サブウェポンの弾が、狙っていない的をよける進路を選ぶのに使う
	float GetTargetMaxHitRadius(int index) const;

	/// <summary>
	/// サブウェポンの弾が着いた的を壊す(壊れた位置は、弾が当たって壊れたときと同じく GetDestroyedPositions() に足す)
	/// 的の Update() の後に呼ぶ(Update() の最初に壊れた位置の記録を消すため)
	/// </summary>
	/// <param name="index">壊す的の番号</param>
	/// <returns>生きていて壊したとき true(範囲外か、もう壊れていたときは false)</returns>
	bool DestroyTarget(int index);

	// すべての的を生存状態に戻す
	void Reset();

	// 的ごとに生存しているかを取得(チェックポイントを通ったときに、壊した的を覚えておくのに使う)
	std::vector<bool> GetAliveStates() const;
	// 的ごとの生存状態を、GetAliveStates()で取得した状態に戻す(チェックポイントからやり直すときに使う)
	void RestoreAliveStates(const std::vector<bool>& aliveStates);

	/// <summary>
	/// 鍵の的が残っていて出ていないレールに true を入れる(鍵の的が無いレールと、鍵の的をすべて壊したレールはそのまま)
	/// </summary>
	/// <param name="lockedRails">レールごとに、出ていないかを受け取る配列(呼び出し側でレールの本数分を false で用意しておく)</param>
	void FillLockedRails(std::vector<bool>& lockedRails) const;

	/// <summary>
	/// 指定ステージの鍵の的がすべて残っているときに、出ていないレールに true を入れる(今のステージ以外のレールを描くのに使う)
	/// </summary>
	/// <param name="stageIndex">調べるステージの番号</param>
	/// <param name="lockedRails">レールごとに、出ていないかを受け取る配列(呼び出し側でレールの本数分を false で用意しておく)</param>
	void FillStageLockedRails(int stageIndex,std::vector<bool>& lockedRails) const;

	// 指定したレールが、鍵の的を壊すと出るレールか(飛び移り方の案内を出すかの判定に使う)
	bool IsKeyRail(int railIndex) const;

	// 生存している的を描画する
	void Draw();

	// 直前のUpdate()で壊れた的の座標の一覧を取得(撃破演出・連鎖数の加算に使う)
	const std::vector<Engine::Vector3>& GetDestroyedPositions() const{ return destroyedPositions_; }
	// 配置されている的の総数を取得
	int GetTotalCount() const{ return static_cast<int>(targets_.size()); }
	// 壊された的の数を取得
	int GetDestroyedCount() const;

private:
	// 的
	struct Target{
		std::unique_ptr<Engine::Obj3D> obj;
		Engine::Vector3 position;
		bool isAlive = true;
		// 壊すと出るレールのインデックス(-1: 鍵の的ではない)
		int unlockRailIndex = -1;
		// 鍵の的のモデル(鍵の絵の画像)で描いているか
		bool isKeyModel = false;
		// カメラの方を向き続けるか(false のときは rotation の向きで固定する)
		bool facesCamera = true;
		// カメラの方を向き続けないときの向き(ラジアン)
		Engine::Vector3 rotation = {0.0f, 0.0f, 0.0f};
		// 見た目の大きさ(狙えているか・いないかの大きさを、ばねで追わせた値)と、その変わる速さ(1秒あたり)
		float displayScale = kNormalScale;
		float displayScaleVelocity = 0.0f;
		// 近づいて現れたか(現れる前は描かず、狙えず、当たらない)と、現れ始めてからの経過時間(秒)
		bool isAppeared = false;
		float appearTimer = 0.0f;
	};

	// 配置エディターの内容を的のリストに反映する
	void SyncFromEditor();

	Engine::Obj3dCommon* objCommon_ = nullptr;

	// 調整項目を登録したGlobalVariablesのグループ名
	std::string paramGroup_;

	// 的の配置エディター(的の座標はこちらが保持し、こちらは毎フレーム同期する)
	std::unique_ptr<TargetEditor> editor_;

	// 的に使う円盤モデル(当たり判定で境界球を求めるのに使う)
	Engine::Model* model_ = nullptr;

	// 的のリスト
	std::vector<Target> targets_;

	// 直前のUpdate()で壊れた的の座標(Update()の最初に空にする)
	std::vector<Engine::Vector3> destroyedPositions_;
	// 直前の Update() で鍵の的を壊したか
	bool hasDestroyedKeyTarget_ = false;
	// 直前の Update() と、その後の DestroyTarget() で壊れた鍵の的と、出たレール(Update()の最初に空にする)
	std::vector<UnlockedRail> unlockedRails_;
	// 鍵の的を脈打たせるための経過時間(秒)
	float keyPulseTimer_ = 0.0f;

	// 照準判定の許容角度の初期値(ラジアン、約5度。保存済みJSONがあればそちらが優先される)
	static constexpr float kDefaultAimHitAngle = 0.09f;
	// 狙えているときの表示スケール(少し大きくして視覚的にフィードバックする)
	static constexpr float kAimedScale = 0.6f;
	// 狙えていないときの表示スケール
	static constexpr float kNormalScale = 0.4f;
	// 鍵の的を普通の的より大きくする倍率(見落とされないよう、狙えているときも同じ倍率を掛ける)
	static constexpr float kKeyTargetScaleRate = 1.5f;
	// 鍵の的を脈打たせる大きさの幅(大きさに対する割合)と速さ(1秒あたりの位相の進み、ラジアン)
	static constexpr float kKeyPulseAmplitude = 0.12f;
	static constexpr float kKeyPulseSpeed = 5.0f;
	// 的の模様に掛ける色(白。普通の的も鍵の的も画像の色のまま出す)
	static constexpr Engine::Vector4 kNormalTargetColor = {1.0f, 1.0f, 1.0f, 1.0f};
	// Editモードで配置エディターが選択中の的の色(どの的を選んでいるかSceneビューで分かるよう、普通の的・鍵の的と違う黄色にする)
	static constexpr Engine::Vector4 kSelectedTargetColor = {1.0f, 0.85f, 0.1f, 1.0f};
	// カメラと的が重なっているとみなす距離(向きが定まらないため照準判定をしない)
	static constexpr float kMinAimDistance = 0.001f;
	// 見た目の大きさを、狙えているか・いないかの大きさへ追わせるばねの強さと、揺れを収める強さ
	// 減衰を弱めにして(臨界減衰の半分)、少し行き過ぎてから収まり、弾むように見せる
	static constexpr float kAimScaleStiffness = 400.0f;
	static constexpr float kAimScaleDamping = 20.0f;
	// 普通の的が現れる、カメラからの距離
	// サブウェポンが狙う距離(プレイヤーから 25)にカメラとプレイヤーの間の距離(3)を足しても届かないものを狙わないよう、それより遠くにする
	static constexpr float kAppearDistance = 30.0f;
	// 鍵の的が現れる、カメラからの距離
	// 鍵の的の目印・案内を出す距離(プレイヤーから 35。GameScene の kKeyTargetGuideDistance)より遠くにし、見えない鍵の的に目印を出さないようにする
	static constexpr float kKeyTargetAppearDistance = 40.0f;
	// 現れるときに、0 から弾んで元の大きさになるまでの時間(秒)
	static constexpr float kAppearDuration = 0.35f;
};
