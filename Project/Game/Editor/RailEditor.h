#pragma once
#include "MyMath.h"
#include "Model.h"
#include "EditHistory.h"
#include "EditorDocumentManager.h"
#include "objects/StageInfo.h"
#include "objects/FrameKind.h"
#include <array>
#include <vector>
#include <memory>
#include <optional>
#include <string>
#include <cstdint>
#include <limits>

// クラスの前方宣言
namespace Engine{
	class Obj3D;
	class Obj3dCommon;
}

class RailEditor : public IEditorDocument{
public:
	// レールの制御点を表す構造体
	struct ControlPoint{
		Engine::Vector3 position; // 制御点の3D座標
		Engine::Vector3 rotation; // 通過時のカメラの角度
		float speed;      // 次の点への移動速度

		// レール間分岐移動用のデータ
		int branchTargetRailIndex = -1;  // 分岐先レールのインデックス(-1: 分岐なし)
		int branchTargetPointIndex = -1; // 分岐先レール側の対応する制御点インデックス

		// チェックポイントにするか(この制御点を通った後にレールから落ちたら、この制御点の位置からやり直す)
		bool isCheckpoint = false;

		// この制御点を通ったときに目の前へ出す、左右2つの枠の種類(FrameKind::Kind の番号。FrameKind::kNone なら出さない)
		// 片方だけ設定したときは、その枠1つだけを出す
		int frameLeftKind = FrameKind::kNone;
		int frameRightKind = FrameKind::kNone;

		// 編集履歴で、変更があったかを比べるのに使う
		bool operator==(const ControlPoint&) const = default;
	};

	// 着地判定(オフレール時、全レール中から最も近いレールを探す)用の結果
	struct NearestRailResult{
		int railIndex = -1;    // 最も近いレールのインデックス(レールが1本も無い場合は-1)
		float t = 0.0f;        // そのレール上での進行度(0〜1)
		float distance = 0.0f; // そのレールまでの距離

		// 最近傍点のワールド座標
		// 着地判定で水平距離と高さを別々に見るために使う(呼び出し側での再計算を避けるため、探索時の値をそのまま返す)
		Engine::Vector3 position = {0.0f, 0.0f, 0.0f};
	};

	RailEditor();
	~RailEditor() override;

	// 初期化処理
	void Initialize(Engine::Obj3dCommon* objCommon,int initialStageIndex);
	// 更新処理（ImGuiでの編集など）
	void Update();
	// デバッグ用の描画処理
	void Draw();

	// レール上の座標を取得 (t: 0〜1)。対象はアクティブなレール
	Engine::Vector3 GetPositionOnRail(float t) const;
	// レール上の回転を取得 (t: 0〜1)。対象はアクティブなレール
	Engine::Vector3 GetRotationOnRail(float t) const;
	// レール上の正規化された進行方向を取得 (t: 0〜1)。対象はアクティブなレール
	Engine::Vector3 GetForwardOnRail(float t) const;
	// レール上の速度(各制御点のSpeed値を補間したもの)を取得 (t: 0〜1)。対象はアクティブなレール
	float GetSpeedOnRail(float t) const;
	// 進行度tの位置からレールに沿ってdistance(ワールド座標の距離)だけ進んだ先の進行度を取得。対象はアクティブなレール
	// 制御点間の距離に関係なく一定の速さで進めるために使う
	float AdvanceTByDistance(float t,float distance) const;

	// 全レールの中から、指定したワールド座標に最も近いレール・進行度・距離を求める(着地先レールの探索用)
	// excludeRailIndexに指定したレールは探索対象から外す(-1: 除外なし。並走レールへの乗り換えで今のレールを外すのに使う)
	// 鍵の的が残っていて出ていないレールも探索対象から外す
	NearestRailResult FindNearestRail(const Engine::Vector3& worldPos,int excludeRailIndex = -1) const;

	// 編集・プレイするステージを切り替える(切り替えた先のステージの0番のレールをアクティブにする)
	// ステージごとのレールはすべて読み込んであり、切り替えても保存していない変更は消えない
	void SetStageIndex(int stageIndex);
	// 今編集・プレイしているステージの番号を取得
	int GetStageIndex() const{ return stageIndex_; }
	// 一覧でステージが選び直されていれば、そのステージの番号をoutStageIndexに入れてtrueを返す(1回読むと消える)
	// 的・敵のエディターも同じステージに合わせて切り替えるため、切り替える処理はGameScene側で行う
	bool ConsumeStageChangeRequest(int& outStageIndex);

	// 指定インデックスのレールをアクティブなレールとして切り替える(Playモードでのレール乗り換えにも使用)
	void SwitchActiveRail(int index);
	// 現在アクティブなレールのインデックスを取得(デバッグ表示用)
	int GetActiveRailIndex() const;
	// 読み込まれている全レールの本数を取得(デバッグ表示用)
	int GetRailCount() const;
	// 今のステージの指定したレールがゴールのレールか(ほかのレールは終点でレールから外れるが、ゴールのレールは終点で止まる)
	// 乗るとゴールの的が現れて先を並走し、終点で止まった後もゴールの的を壊すまで撃ち続けられる
	bool IsGoalRail(int railIndex) const;
	// 今のステージの指定したレールがループするレールか(終点と始点がつながっていて、進行度が1を越えたら0へ回って何周でも回れる)
	bool IsLoopRail(int railIndex) const;
	/// <summary>
	/// 今のステージの指定したレールに、終点で自動で飛び移る先のレールが決めてあれば、そのレールと乗る位置を求める
	/// </summary>
	/// <param name="railIndex">終点に着いたレール</param>
	/// <param name="outRailIndex">飛び移る先のレール</param>
	/// <param name="outT">飛び移る先のレールの上で、終点に最も近い位置の進行度</param>
	/// <returns>飛び移る先があれば true(決めていない・出ていないレール・曲線を作れないレールのときは false)</returns>
	bool FindEndTransfer(int railIndex,int& outRailIndex,float& outT) const;
	// 指定したワールド座標が、分かれ道の反対側の道にあるか(アクティブなレールより、終点で同じレールへ合流するほかのレールに近ければ true)
	// 分かれ道でないレールでは、いつも false を返す
	bool IsOnOppositeRoute(const Engine::Vector3& worldPos) const;

	// アクティブなレールの制御点数を取得
	int GetControlPointCount() const;
	// 進行度tから、直近に通過した制御点のインデックスを取得(対象はアクティブなレール)
	int GetControlPointIndexFromT(float t) const;
	// アクティブなレールの、指定した制御点を通る位置の進行度を取得(曲線が通らない両端の制御点は、曲線の始点・終点の進行度にする)
	float GetTOfControlPoint(int index) const;
	// アクティブなレールで、進行度tまでに通ったチェックポイントのうち、最も先にある制御点のインデックスを取得(-1: まだ通っていない)
	int FindPassedCheckpoint(float t) const;
	// アクティブなレールで、進行度tまでに通った枠を出す制御点のうち、最も先にある制御点のインデックスを取得(-1: まだ通っていない)
	int FindPassedFrameChoicePoint(float t) const;
	// アクティブなレールの、指定した制御点の情報を取得する(枠の種類を読むのに使う。範囲外のときは既定の制御点を返す)
	const ControlPoint& GetControlPoint(int index) const;

	// 一覧で選択中の制御点のインデックスを取得(-1: 未選択。対象はアクティブなレール)
	int GetSelectedPointIndex() const{ return selectedPointIndex_; }
	// 指定レールをアクティブにして、指定した制御点を選択する(Playから戻ったときに、Play前の編集対象に戻すのに使う)
	void SelectPoint(int railIndex,int pointIndex);

	// 「Focus」で選択中の制御点にカメラを寄せる操作があれば、その位置をoutPositionに入れてtrueを返す(1回読むと消える)
	// カメラはGameSceneが持っているため、寄せる処理はGameScene側で行う
	bool ConsumeFocusRequest(Engine::Vector3& outPosition);

	// レールの全長から走り切るまでの秒数を求めるときの、全体の速さ(Playerの調整項目railSpeed)を設定する
	// 調整項目はGameScene側で読むため、同じ値を二重に持たないよう外から渡してもらう
	void SetBaseRailSpeed(float speed){ baseRailSpeed_ = speed; }

	// ImGui非表示時でもキー操作で表示切り替えを行うための関数(対象はアクティブなレール)
	void ToggleShowControlPointModels();
	void ToggleShowCurve();

	// アクティブなレールの、進行度tの位置までをインクで塗った区間に含める(Play中にレールの見た目を塗るのに使う)
	void PaintActiveRail(float t);
	// 全ステージの全レールの塗った区間を消す(リスタート時に呼ぶ)
	void ClearPaint();
	/// <summary>
	/// 今のステージの指定したレールの管の色を、指定した色へ寄せて描く(ボスが輪を塗り返す予告・攻撃の見た目に使う)
	/// </summary>
	/// <param name="railIndex">色を変えるレール</param>
	/// <param name="color">寄せる先の色</param>
	/// <param name="rate">寄せる割合(0で元の色、1で指定した色)</param>
	void SetRailTint(int railIndex,const Engine::Vector4& color,float rate);
	// 全ステージの全レールの管の色を元に戻す
	void ClearRailTints();

	/// <summary>
	/// 鍵の的が残っていて出ていないレールを反映する(Play中に毎フレーム呼ぶ)
	/// 出ていないレールは点線で描き、着地・乗り換えの対象から外す。出ていなかったレールが出たときは、始点から終点へ管を伸ばす
	/// </summary>
	/// <param name="lockedRails">レールごとに、出ていないか(レールの並びと同じ)</param>
	/// <param name="growSpeed">管を伸ばす速さ(1秒あたりに伸びるレールに沿った長さ)</param>
	/// <param name="deltaTime">管を伸ばす演出を進める時間(秒)</param>
	void UpdateRailLocks(const std::vector<bool>& lockedRails,float growSpeed,float deltaTime);
	// 管を伸ばす演出を飛ばして、出ていないレールをすぐに反映する(リスタート・チェックポイントからのやり直しで使う)
	void ResetRailLocks(const std::vector<bool>& lockedRails);
	/// <summary>
	/// 今のステージの指定したレールが、出てから管を伸ばしている最中なら、伸びている先端の位置を求める
	/// (鍵の的を壊して出たレールに沿って、先端からしぶきを出すのに使う)
	/// </summary>
	/// <param name="railIndex">調べるレール</param>
	/// <param name="outPosition">伸びている先端の位置</param>
	/// <returns>管を伸ばしている最中なら true(出ていない・伸ばしきった・管を作っていないときは false)</returns>
	bool GetGrowingTubeTip(int railIndex,Engine::Vector3& outPosition) const;
	// まだ塗っていないレールの管の色を取得(伸びている先端のしぶきを、レールと同じ色にするのに使う)
	static Engine::Vector4 GetUnpaintedRailColor();
	/// <summary>
	/// 指定ステージのレールに、出ていないレールをすぐに反映する
	/// Play中は今のステージ以外のレールもスタート台から見えるよう描くため、そのステージの鍵の的から求めた出方を渡してもらう
	/// </summary>
	/// <param name="stageIndex">反映するステージの番号</param>
	/// <param name="lockedRails">レールごとに、出ていないか(そのステージのレールの並びと同じ)</param>
	void ResetStageRailLocks(int stageIndex,const std::vector<bool>& lockedRails);
	// 指定ステージのレールの本数を取得
	int GetStageRailCount(int stageIndex) const;

	// 着地できる範囲の描画に使う水平方向の許容距離を設定する
	// 判定値そのものはGameScene側が持っているため、同じ値を二重に持たないよう外から渡してもらう
	void SetLandingRangeRadius(float radius){ landingRangeRadius_ = radius; }

	// アクティブなレールの全制御点の中心座標を取得
	Engine::Vector3 GetControlPointsCenter() const;
	// アクティブなレールの全制御点を囲む範囲の半径を取得
	float GetControlPointsRadius() const;

	// 全ステージの全レールの制御点をそれぞれ対応するJSONファイルに保存する
	void SaveToJson() override;
	// 全ステージの全レールの制御点をJSONファイルから読み込む(ディスクに存在する分だけ連番でレールを復元する)
	void LoadFromJson();

	// 未保存の一覧に出す名前
	const char* GetDocumentName() const override{ return "Rail"; }
	// 1つ前の状態に戻す(Ctrl+Z)
	bool UndoEdit() override;
	// Undoで戻した状態をやり直す(Ctrl+Y)
	bool RedoEdit() override;
	// 保存していない変更があるか
	bool IsModified() const override{ return history_.IsModified(); }

	// Play中のレール本体の管の半径(着地できる範囲も、見た目の管の太さに合わせるために使う)
	static constexpr float kTubeRadius = 0.05f;

private:
	// 編集履歴に残す、1本分のレールのデータ(描画用オブジェクトなどを除いた、保存する内容だけ)
	struct RailSnapshot{
		std::string name;
		std::vector<ControlPoint> controlPoints;
		bool isGoalRail = false;
		bool isLoop = false;
		int endTransferRailIndex = kNoEndTransferRail;
	};
	using RailsSnapshot = std::vector<RailSnapshot>;
	// 編集履歴に残す、全ステージ分のレールのデータ(並びはステージの番号と同じ)
	using StagesSnapshot = std::array<RailsSnapshot,StageInfo::kStageCount>;

	// レールの全長と走り切るまでの秒数(目安)
	struct RailStats{
		float length = 0.0f;           // レールの全長
		float time = 0.0f;             // 走り切るまでの秒数
		float lengthToSelected = 0.0f; // レールの始点から選択中の制御点までの長さ
		float timeToSelected = 0.0f;   // レールの始点から選択中の制御点までの秒数
	};

	// 1本分のレールが持つデータ一式(制御点+描画用オブジェクト+表示設定)
	struct Rail{
		std::string name;                                   // レール名(UI表示・保存ファイル名の目印用)
		std::vector<ControlPoint> controlPoints;            // 制御点を保存する配列
		bool isGoalRail = false;                            // ゴールのレールか(終点で止まり、乗るとゴールの的が現れる)
		bool isLoop = false;                                // ループするレールか(最後の制御点から最初の制御点へつながり、何周でも回れる)
		int endTransferRailIndex = kNoEndTransferRail;      // 終点に着いたら自動で飛び移る先のレール(kNoEndTransferRail: 飛び移らない)
		// ループするレールの曲線の計算に使う制御点の並び(RefreshLoopCurvePoints()で作る。ループしないレールでは空)
		// 最後の制御点を先頭に、最初の2つの制御点を末尾に足した並びにすると、ループしないレールと同じ計算のまま、すべての制御点を通って1周する曲線になる
		std::vector<ControlPoint> loopCurvePoints;
		std::vector<std::unique_ptr<Engine::Obj3D>> pointObjects;   // 制御点描画用の3Dオブジェクト群

		// Play中にレールの本体として描く管(レールに沿った1本のモデル。BuildTubes()で頂点から作る)
		// 管を1区間ずつ別のオブジェクトで描くと描画の命令が区間の数だけ増えて重いため、1本のモデルにまとめる
		std::unique_ptr<Engine::Model> tubeModel;
		// 管を描くオブジェクト(塗っていない区間用と塗った区間用。同じモデルを、インデックスの範囲を分けて描く)
		std::unique_ptr<Engine::Obj3D> tubeObject;
		std::unique_ptr<Engine::Obj3D> paintedTubeObject;
		// 管の区間数(区間ごとのインデックスの数は同じため、塗った区間をインデックスの範囲に直すのに使う)
		uint32_t tubeSegmentCount = 0;
		// 管を作ったときの制御点(変わっていなければ、Playに入り直しても管を作り直さない)
		std::vector<ControlPoint> tubeBuiltControlPoints;

		bool showControlPointModels = true;                 // 制御点の球体モデルの描画フラグ
		bool showCurve = true;                              // 曲線表示フラグ

		// インクで塗った区間(進行度の範囲)。乗った位置から進んだ位置までを塗る
		bool isPainted = false;
		float paintStartT = 0.0f;
		float paintEndT = 0.0f;
		// 管の色を一時的に寄せる先の色と、寄せる割合(SetRailTint()で受け取る。0なら元の色)
		Engine::Vector4 tintColor = {1.0f, 1.0f, 1.0f, 1.0f};
		float tintRate = 0.0f;

		// 出ていないレールとして描く点線(管と同じ頂点のうち、点線の区間の三角形だけを持つモデルと、それを描くオブジェクト)
		std::unique_ptr<Engine::Model> dashedTubeModel;
		std::unique_ptr<Engine::Obj3D> dashedTubeObject;
		// 鍵の的が残っていて、レールが出ていないか(着地・乗り換えの対象から外す)
		bool isLocked = false;
		// レールが出てから、始点から伸ばした管の長さ(レールに沿った長さ。伸ばす演出をしないときはkFullyGrownLength)
		float unlockGrownLength = kFullyGrownLength;
		// 管の始点から各輪(区間の境目)までの、レールに沿った長さ(管を伸ばした長さから、描く区間を求めるのに使う)
		std::vector<float> tubeRingDistances;

		// Edit中に曲線を描く細い管(レールに沿った1本のモデル。UpdateEditTubes()で頂点から作る)
		// 曲線の点を1つずつ別のオブジェクトで描くと描画の命令が点の数だけ増えて重いため、1本のモデルにまとめる
		std::unique_ptr<Engine::Model> curveModel;
		std::unique_ptr<Engine::Obj3D> curveObject;
		// Edit中に着地できる範囲の境界を描く細い管(レールの左右2本を1つのモデルにまとめ、1回の描画で済ませる)
		std::unique_ptr<Engine::Model> landingRangeModel;
		std::unique_ptr<Engine::Obj3D> landingRangeObject;
		// Edit中の管を作ったときの制御点と着地できる範囲の距離(変わっていなければ作り直さない)
		std::vector<ControlPoint> editTubeBuiltControlPoints;
		float editTubeBuiltLandingRangeRadius = 0.0f;
	};

	// 制御点の描画用の3Dオブジェクト生成(modelPathで使うモデルを指定する)
	std::unique_ptr<Engine::Obj3D> CreatePointObject(const std::string& modelPath);
	// 輪の中心ringCentersを順に通る、半径radiusの管の頂点とインデックスをmodelDataの末尾に足す(Play中の管とEdit中の曲線・着地範囲で共用)
	static void AppendTubeMesh(const std::vector<Engine::Vector3>& ringCenters,float radius,Engine::Model::ModelData& modelData);
	// Edit中の曲線と着地できる範囲の管を、レールの形に合わせて作る(形・着地範囲の距離が前回から変わったときだけ作り直す)
	void UpdateEditTubes(Rail& rail);
	// Edit中の管のモデルを新しい頂点に差し替える(頂点の数が同じなら頂点バッファを書き換えるだけにし、GPUのバッファを作り直さない)
	void ApplyEditTubeModel(std::unique_ptr<Engine::Model>& model,std::unique_ptr<Engine::Obj3D>& object,Engine::Model::ModelData&& data);
	// Play中のレール本体の管のモデルを、レールに沿った頂点から作る(前回作ったときから形が変わったレールだけ作り直す)
	// Play中はレールの形が変わらないため、Playに入ってから最初の描画で1回だけ呼ぶ
	void BuildTubes();
	// Play中のレール本体を、塗った区間とそれ以外で色を分けて管として描画する(1本のレールにつき最大3回の描画で済む。出ている途中のレールは点線の分で1回増える)
	void DrawTubes();
	// 管の区間番号segmentより手前にある、点線の区間の数を求める(点線のモデルの中で描き始める位置を求めるのに使う)
	static uint32_t CountDashedSegmentsBefore(uint32_t segment);
	// rail.pointObjectsの個数をrail.controlPointsに同期
	void SyncPointObjectsToControlPoints(Rail& rail);
	// 制御点数pointCountのレールで、Edit中の曲線の管の輪の数を求める
	size_t GetCurveSampleCount(size_t pointCount) const;
	// レールの末尾を延長する位置に置く制御点を求める(末尾2点の向きにそのまま伸ばす)
	ControlPoint ComputeExtendedPoint(const std::vector<ControlPoint>& controlPoints) const;
	// 指定インデックスの位置に制御点を挿入し、その制御点を選択状態にする
	void InsertControlPoint(Rail& rail,size_t insertIndex,const ControlPoint& point);
	// 指定した制御点の直後に、その制御点から始まる螺旋(らせん階段のような形)の制御点をまとめて挿入する(形はspiral_の設定で決める)
	void GenerateSpiral(Rail& rail,size_t startIndex);
	// 新しいレールを1本追加し、アクティブなレールとして切り替える
	void AddRail();
	// railsの末尾に、制御点1つだけの新しいレールを足す(アクティブなレールは変えない)
	void AppendRail(std::vector<Rail>& rails);
	// 指定ステージのレールの配列を取得(編集中のステージはrails_、それ以外は預けてある配列)
	std::vector<Rail>& GetStageRails(int stageIndex);
	const std::vector<Rail>& GetStageRails(int stageIndex) const;
	// ステージとレールのインデックスから保存先ファイルパスを求める(resource/stage/stage1/rail/rail0.json など)
	std::string GetRailFilePath(int stageIndex,int railIndex) const;
	// 曲線の計算に使う制御点の並びを取得(ループするレールはloopCurvePoints、それ以外は制御点そのまま)
	const std::vector<ControlPoint>& GetCurvePoints(const Rail& rail) const;
	// ループするレールの曲線の計算に使う制御点の並びを、今の制御点から作り直す(ループしない・制御点が足りないレールでは空にする)
	void RefreshLoopCurvePoints(Rail& rail);
	// 全ステージの全レールのloopCurvePointsを作り直す(制御点・ループの設定が変わりうる編集・読み込み・Undoの後に呼ぶ)
	void RefreshAllLoopCurvePoints();
	// 進行度tと制御点配列から、レール上の座標を計算する(GetPositionOnRail・全レール描画で共用)
	Engine::Vector3 ComputePositionOnRail(const std::vector<ControlPoint>& controlPoints,float t) const;
	// 指定ワールド座標に最も近いレール上の進行度tを計算する(粗いサンプリング+三分探索で絞り込み)
	float ComputeNearestTOnRail(const std::vector<ControlPoint>& controlPoints,const Engine::Vector3& worldPos) const;
	// 進行度tから、Catmull-Romの区間番号と区間内の進行度を求める(制御点4つ以上が前提)
	// 位置・ロール・速度で同じ区間分けを使い、制御点に設定した値がその制御点の位置で効くようにする
	void ComputeCurveSegment(size_t pointCount,float t,size_t& outSegment,float& outLocalT) const;
	// 進行度tと制御点配列から、レール上の速度(各制御点のSpeed値を補間したもの)を計算する(GetSpeedOnRail・全長の計算で共用)
	float ComputeSpeedOnRail(const std::vector<ControlPoint>& controlPoints,float t) const;
	// アクティブなレールの全長と走り切るまでの秒数、始点から選択中の制御点までの長さと秒数を求める
	RailStats ComputeActiveRailStats() const;

	// 今の全ステージのレールの状態を編集履歴に残す形で取得する
	StagesSnapshot MakeSnapshot() const;
	// 編集履歴の状態を全ステージのレールに反映する(Undo/Redo用。レールの本数が変わっていれば増減させる)
	void ApplySnapshot(const StagesSnapshot& snapshot);
	// 今のレールの状態が、最後に確定した状態から変わっていれば確定して履歴に積む
	void CommitEditIfChanged();

	// Sceneビュー上で制御点を左ドラッグして動かす処理
	void UpdateMouseDrag();

	// レール1本だけをfilePathのJSONファイルに保存する(SaveToJsonの内部実装。書き込めなかったときはfalse)
	bool SaveRailToFile(const Rail& rail,const std::string& filePath) const;
	// レール1本だけをfilePathのJSONファイルから読み込む(LoadFromJsonの内部実装)
	void LoadRailFromFile(Rail& rail,const std::string& filePath);
	// 全ステージのレールをJSONファイルから読み込む(編集履歴には触れない。起動時とLoadFromJsonで使う)
	void LoadRailsFromFiles();

	// 編集・プレイしているステージの全レールの配列
	// ほかの処理はすべてこの配列を見るため、ステージを切り替えるときは中身をstoredStageRails_と入れ替える
	std::vector<Rail> rails_;
	// 編集・プレイしていないステージのレールを預けておく場所(並びはステージの番号と同じ。編集中のステージの分は空)
	std::array<std::vector<Rail>,StageInfo::kStageCount> storedStageRails_;
	int stageIndex_ = 0;            // 編集・プレイしているステージの番号
	int activeRailIndex_ = 0;       // 現在編集・使用中のレールのインデックス(このレールだけ黄色で描画する)
	// 一覧でステージが選び直されたときの、選んだステージの番号(-1: 選び直していない)
	int requestedStageIndex_ = kNoStageRequest;

	// Hierarchy的な一覧(制御点リスト)で選択中の制御点インデックス(-1: 未選択)
	int selectedPointIndex_ = -1;

	// 着地できる範囲の表示ON/OFF(全レールまとめて切り替える。ImGuiのチェックボックスから操作する)
	bool showLandingRange_ = false;
	// 着地できる範囲の水平方向の許容距離(GameSceneの判定値をSetLandingRangeRadius()で受け取る)
	float landingRangeRadius_ = kDefaultLandingRangeRadius;

	// Play中のレール本体の管の行列を求め終えたか(Edit中はレールが編集されうるためfalseに戻す)
	bool areTubesBuilt_ = false;

	// 編集履歴(Undo/Redo)と、保存していない変更があるかの管理
	EditHistory<StagesSnapshot> history_;
	// シーンが切り替わってエディターが破棄されたときに、保存していなかった変更を取っておく場所(次に作ったエディターで戻す)
	// クリア・ゲームオーバーなどでシーンが切り替わると、エディターは作り直されてファイルから読み込み直すため、取っておかないと消えてしまう
	// ファイルには書き込まず、戻した後も「未保存」のままにして、保存するか(Save)捨てるか(Load・Ctrl+Z)を選べるようにする
	static inline std::optional<StagesSnapshot> unsavedStash_;

	// 「Focus」で選択中の制御点にカメラを寄せる操作があったか
	bool hasFocusRequest_ = false;

	// レールの全長から走り切るまでの秒数を求めるときの全体の速さ(GameSceneからSetBaseRailSpeed()で受け取る)
	float baseRailSpeed_ = 0.0f;

	// Sceneビュー上での制御点のドラッグ
	bool isPointDragMode_ = false;                   // ONの間だけSceneビュー上で制御点を掴める(的・敵の配置と同時に掴まないよう初期はOFF)
	bool keepsHeightWhileDragging_ = true;           // ONなら高さを変えずに水平方向だけ動かす(高さはPositionのYで調整する)

	// 螺旋を作るときの設定(ImGuiで変える。作った後の制御点は普通の制御点と同じように保存・編集できる)
	struct SpiralSettings{
		float radius = 8.0f;        // 螺旋の半径(真上から見た円の半径)
		float risePerTurn = 6.0f;   // 1周で上がる高さ(負の値なら下がる)
		float turns = 2.0f;         // 何周するか
		int pointsPerTurn = 8;      // 1周に置く制御点の数(多いほど円に近くなる)
		bool turnsRight = true;     // 右回り(真上から見て時計回り)か
	};
	SpiralSettings spiral_;
	bool isDragging_ = false;                        // ドラッグ中かどうか
	Engine::Vector3 dragPlaneNormal_ = {0.0f, 1.0f, 0.0f};   // ドラッグ面の法線
	Engine::Vector3 dragPlanePoint_ = {0.0f, 0.0f, 0.0f};    // ドラッグ面が通る点(掴んだ瞬間の制御点の座標)
	Engine::Vector3 dragOffset_ = {0.0f, 0.0f, 0.0f};        // 掴んだ位置と制御点の座標とのずれ(掴んだ瞬間に跳ばないようにする)

	Engine::Obj3dCommon* objCommon_ = nullptr; // 3Dオブジェクト共通設定へのポインタ

	// ステージを選び直していないことを表す値
	static constexpr int kNoStageRequest = -1;
	// 終点で飛び移る先のレールを決めていないことを表す値
	static constexpr int kNoEndTransferRail = -1;
	// ループするレールとして扱える制御点の数の下限(これ未満だと輪にならないため、ループしないレールと同じ扱いにする)
	static constexpr size_t kMinLoopPointCount = 3;
	// ループするレールで1周にあたる進行度
	static constexpr float kLoopLapT = 1.0f;

	// 螺旋の設定で使える範囲(半径が小さすぎると急カーブになり、1周の点が少なすぎると円に見えないため)
	static constexpr float kMinSpiralRadius = 1.0f;
	static constexpr float kMinSpiralTurns = 0.25f;
	static constexpr int kMinSpiralPointsPerTurn = 4;
	static constexpr int kMaxSpiralPointsPerTurn = 32;

	// マウスで制御点を掴めるとみなす、レイから制御点までの距離
	static constexpr float kPickRadius = 0.5f;
	// 走り切るまでの秒数を求めるとき、速さがこれ未満の区間は止まっているとみなして数えない(0除算防止)
	static constexpr float kMinStatsSpeed = 1e-4f;

	// レール曲線可視化の、Catmull-Romの1区間あたりのサンプリング分割数
	// レールを延長して区間が増えても曲線が角ばらないよう、区間数に比例させる
	static constexpr int kCurveSamplesPerSegment = 20;

	// Play中のレール本体の管の、Catmull-Romの1区間あたりの分割数(多いほど曲がりがなめらかになる)
	// 曲線の点列と同じく、レールを延長しても管が角ばらないよう区間数に比例させる
	static constexpr int kTubeSegmentsPerRailSegment = 24;
	// 管の輪の周りの分割数(細い管のため、少なめでも丸く見える)
	static constexpr uint32_t kTubeSideCount = 8;
	// 四角形1つを三角形2つで描くときのインデックスの数
	static constexpr uint32_t kTubeIndicesPerQuad = 6;
	// 出ていないレールの点線の、1周期の管の区間数と、そのうち描く区間数(Catmull-Romの1区間に3本の線が入る)
	static constexpr uint32_t kDashPeriodSegments = 8;
	static constexpr uint32_t kDashDrawSegments = 4;
	// 管を伸ばしきった状態として扱う長さ(どのレールの全長よりも長い)
	static constexpr float kFullyGrownLength = (std::numeric_limits<float>::max)();
	// 管の向きを求めるベクトルの長さがこれ未満なら、向きが定まらないとみなして前の向きを使う
	static constexpr float kMinTubeDirectionLength = 1e-4f;

	// 着地できる範囲の水平方向の許容距離の初期値(SetLandingRangeRadius()で上書きされる)
	static constexpr float kDefaultLandingRangeRadius = 1.0f;

	// 最近傍点探索用の定数
	// 粗いサンプリングの分割数(精度と負荷のバランスをとった値)
	static constexpr int kNearestSearchSampleCount = 200;
	// 粗探索後、三分探索で絞り込む反復回数
	static constexpr int kNearestRefineIterationCount = 20;

	// 距離から進行度を求めるときに使う定数
	// 進行度1あたりの移動距離を前後の座標の差分で求めるときの、進行度tの刻み幅
	static constexpr float kArcLengthSampleDelta = 0.001f;
	// 進行度1あたりの移動距離がこれ未満なら、制御点が重なっているとみなして進行度を進めない(0除算防止)
	static constexpr float kMinDistancePerT = 1e-5f;
};