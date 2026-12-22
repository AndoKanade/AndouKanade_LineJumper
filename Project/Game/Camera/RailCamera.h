#pragma once

#include "MyMath.h"
#include <string>

// 前方宣言
namespace Engine{
	class Input;
}
class StartPlatform;

/// <summary>
/// レール追従カメラ(三人称視点のプレイ用カメラ)
/// プレイヤーの基準位置を中心に、基準向きにマウスでの照準オフセットを上乗せした向きで、プレイヤーの後ろ上から映す。
/// レールの曲がりに合わせて向きを少し遅れて追従させ、急に画面が回らないようにする。
/// 回転の中心からカメラまでの間に地面・スタート台があるときは、めり込んで裏側が映らないようカメラを手前へ寄せる。
/// 計算した位置・向きはプレイ用カメラ("default")に反映する。
/// </summary>
class RailCamera{
public:
	RailCamera();
	~RailCamera();

	/// <summary>
	/// 初期化処理(調整項目をGlobalVariablesに登録する)
	/// </summary>
	/// <param name="paramGroup">調整項目を登録するGlobalVariablesのグループ名</param>
	void Initialize(const std::string& paramGroup);

	// 照準オフセットを初期状態(レールの向きそのまま)に戻し、次の更新で追従の遅れなしにレールの向きへ合わせる
	void Reset();

	/// <summary>
	/// 照準オフセットを、見えている向きを変えずに0へ戻す(出発ゲートを開け始めたときに使う)
	/// 照準オフセットの分を追従中の向きへ移すため、その後の更新で基準の向き(レールの正面)へなめらかに回っていく
	/// 照準オフセットを残したままレールへ乗ると、台の上で振り向いていた向きのままステージが始まってしまう
	/// </summary>
	void RecenterAim();

	/// <summary>
	/// 照準を指定した点へ向ける(ループするレールに乗ったときに、輪の中心にいるボスを画面の中央へ入れるのに使う)
	/// 照準オフセットを変えた分を追従中の向きから引くため、見えている向きはその瞬間には変わらず、その後の更新でなめらかに回っていく
	/// 上下は照準の可動範囲に収める
	/// </summary>
	/// <param name="basePosition">カメラ・プレイヤーの共通の基準位置</param>
	/// <param name="baseRotation">カメラ・プレイヤーの共通の基準向き</param>
	/// <param name="target">照準を向ける点</param>
	void TurnAimToward(const Engine::Vector3& basePosition,const Engine::Vector3& baseRotation,const Engine::Vector3& target);

	/// <summary>
	/// 照準を寄せる点(レティクルの近くにいる雑魚敵の中心)を設定する(FPS のようなエイム補正)
	/// 次の Update() で、レティクルがこの点に近いほど強く、照準をこの点へ寄せる。毎フレーム設定し直す(設定しなかったフレームは寄せない)
	/// </summary>
	/// <param name="hasTarget">照準を寄せる点があるか</param>
	/// <param name="target">照準を寄せる点</param>
	void SetAimAssistTarget(bool hasTarget,const Engine::Vector3& target);
	// 照準を寄せ始める、レティクルの方向からの角度(ラジアン。調整項目)
	float GetAimAssistAngle() const;
	// 照準を寄せる相手を探す、カメラからの距離(調整項目。弾が届かない遠くの敵には寄せない)
	float GetAimAssistRange() const;

	/// <summary>
	/// 更新処理(位置・向き・前方/右方向ベクトルを計算し、プレイ用カメラに反映する)
	/// </summary>
	/// <param name="basePosition">カメラ・プレイヤーの共通の基準位置</param>
	/// <param name="baseRotation">カメラ・プレイヤーの共通の基準向き</param>
	/// <param name="isInputEnabled">照準の入力を受け付けるかどうか(プレイ可能な間のみtrue)</param>
	/// <param name="input">入力</param>
	/// <param name="deltaTime">経過時間(秒)。基準向きへの追従の速さに使う</param>
	/// <param name="groundHeight">地面の高さ(カメラがこれより下へめり込まないようにする)</param>
	/// <param name="startPlatform">スタート台(カメラが台にめり込まないようにする。nullptrなら調べない)</param>
	void Update(const Engine::Vector3& basePosition,const Engine::Vector3& baseRotation,bool isInputEnabled,Engine::Input* input,float deltaTime,float groundHeight,const StartPlatform* startPlatform);

	// カメラの位置を取得
	const Engine::Vector3& GetPosition() const{ return position_; }
	// カメラの向き(基準向き+照準オフセット)を取得
	const Engine::Vector3& GetRotation() const{ return rotation_; }
	// カメラの前方ベクトルを取得
	const Engine::Vector3& GetForward() const{ return forward_; }
	// カメラの右方向ベクトルを取得
	const Engine::Vector3& GetRight() const{ return right_; }

private:
	/// <summary>
	/// カメラの回転の中心(基準位置より少し上)から指定した点を向く、左右・上下の向きを求める
	/// カメラは回転の中心から向きの後ろ側へ離して置くため、この向きにするとレティクルがその点に重なる
	/// </summary>
	/// <param name="basePosition">カメラ・プレイヤーの共通の基準位置</param>
	/// <param name="heightOffset">回転の中心の、基準位置からの高さ</param>
	/// <param name="target">向く点</param>
	/// <param name="outYaw">左右の向き(Y軸回転)</param>
	/// <param name="outPitch">上下の向き(X軸回転)</param>
	/// <returns>向きが求まったときtrue(点が回転の中心と重なっているときはfalse)</returns>
	bool ComputeAimAngles(const Engine::Vector3& basePosition,float heightOffset,const Engine::Vector3& target,float& outYaw,float& outPitch) const;

	// 照準を寄せる点があれば、レティクルがその点に近いほど強く照準オフセットを寄せる(追従させた向きを求めた後に呼ぶ)
	void ApplyAimAssist(const Engine::Vector3& basePosition,float heightOffset,float aimPitchLimit,float deltaTime);

	// 調整項目を登録したGlobalVariablesのグループ名
	std::string paramGroup_;

	// プレイヤー入力によるカメラの照準オフセット(レールの向きに上乗せする)
	float aimYawOffset_ = 0.0f;   // 左右(Y軸回転)
	float aimPitchOffset_ = 0.0f; // 上下(X軸回転)

	// 照準を寄せる点(レティクルの近くにいる雑魚敵の中心)と、このフレームで設定されたか
	Engine::Vector3 aimAssistTarget_ = {0.0f, 0.0f, 0.0f};
	bool hasAimAssistTarget_ = false;

	// 基準向きに遅れて追従させた向き(レールの曲がりで画面が急に回らないようにする)
	Engine::Vector3 followRotation_ = {0.0f, 0.0f, 0.0f};
	// 次の更新で追従の遅れなしに基準向きへ合わせるかどうか(リセット直後・初回に使う)
	bool isFollowSnapRequested_ = true;
	// 前の更新での基準向きの左右(曲がる速さを求めるのに使う)
	float prevBaseYaw_ = 0.0f;
	// 基準向きが左右へ曲がっている速さ(ラジアン/秒)をならしたもの
	// らせん・カーブのように曲がり続けている間、追従の遅れで画面がカーブの外側を向いたままにならないよう、この分だけ先回りさせる
	float baseYawSpeed_ = 0.0f;

	// 計算結果
	Engine::Vector3 position_ = {0.0f, 0.0f, 0.0f}; // カメラの位置
	Engine::Vector3 rotation_ = {0.0f, 0.0f, 0.0f}; // カメラの向き
	Engine::Vector3 forward_ = {0.0f, 0.0f, 1.0f};  // 前方ベクトル
	Engine::Vector3 right_ = {1.0f, 0.0f, 0.0f};    // 右方向ベクトル

	// 調整項目の初期値(保存済みJSONがあればそちらが優先される)
	// 三人称視点用に、カメラをレールそのものより少し上に置くオフセット
	static constexpr float kDefaultHeightOffset = 0.8f;
	// プレイヤーの後ろへカメラを離す距離
	static constexpr float kDefaultDistance = 3.0f;
	// 基準向きへの追従の速さ(大きいほど遅れが小さくなる。1秒あたりに残りの差を縮める割合の指数)
	static constexpr float kDefaultFollowSharpness = 8.0f;
	// レールの上下の傾きをカメラの上下の向きへ映す割合(1でそのまま、0で常に水平)
	// 上り・下りのレールで画面が空・地面ばかりを向き、上下の可動範囲が足りなくなるのを防ぐ
	static constexpr float kDefaultPitchFollowRate = 0.5f;
	// 上下の向きの追従の速さ(左右より遅くして、傾きの変わり目で画面がガクッと上下しないようにする)
	static constexpr float kDefaultPitchFollowSharpness = 4.0f;
	// 曲がり続けているときの先回りの強さ(0で先回りしない、1で曲がり続けている間の追従の遅れをちょうど打ち消す)
	static constexpr float kDefaultTurnLeadRate = 1.0f;
	// 曲がる速さをならす速さ(小さいほど、制御点のつなぎ目などでの急な曲がりに先回りが反応しにくくなる)
	static constexpr float kDefaultTurnSpeedSmoothing = 4.0f;
	// 先回りに使う曲がる速さの上限(ラジアン/秒。約230度/秒)
	static constexpr float kMaxTurnLeadYawSpeed = 4.0f;
	// 1フレームで基準向きがこれより速く変わったときは、曲がったのではなくレールの乗り換えなどで向きが切り替わったとみなし、曲がる速さに含めない(ラジアン/秒)
	static constexpr float kYawJumpSpeedThreshold = 10.0f;
	// マウス1移動量あたりの回転量(ラジアン)
	static constexpr float kDefaultMouseSensitivity = 0.0004f;
	// 上下の可動範囲(約29度)
	static constexpr float kDefaultAimPitchLimit = 0.5f;
	// エイム補正: 照準を寄せ始める、レティクルの方向からの角度(ラジアン。約7度)
	static constexpr float kDefaultAimAssistAngle = 0.12f;
	// エイム補正: 照準を寄せる強さ(レティクルが相手の中心にあるときの、1秒あたりに残りのずれを縮める割合の指数。範囲の端では0)
	static constexpr float kDefaultAimAssistStrength = 8.0f;
	// エイム補正: 照準を寄せる相手を探す、カメラからの距離(弾がまっすぐ飛ぶ射程10と、射程を過ぎて落ちながら進む分5に、カメラとプレイヤーの間3を足した距離)
	static constexpr float kDefaultAimAssistRange = 18.0f;

	// カメラを地面・スタート台の面から離しておく距離(近平面がめり込んで裏側が映らない距離)
	static constexpr float kCollisionRadius = 0.3f;

	// 回転前の前方ベクトル
	static constexpr Engine::Vector3 kBaseForward = {0.0f, 0.0f, 1.0f};
	// 回転前の右方向ベクトル
	static constexpr Engine::Vector3 kBaseRight = {1.0f, 0.0f, 0.0f};
	// 照準を向ける点が回転の中心と重なっているとみなす距離(向きが定まらないため照準を変えない)
	static constexpr float kMinAimTargetDistance = 0.001f;
	// 円周率(角度の差を -π〜π に収めるために使う)
	static constexpr float kPi = 3.14159265f;
};
