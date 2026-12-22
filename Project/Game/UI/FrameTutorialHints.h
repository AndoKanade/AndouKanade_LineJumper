#pragma once
#include "MyMath.h"
#include <array>
#include <memory>

// 前方宣言
namespace Engine{
	class Sprite;
	class SpriteCommon;
}

/// <summary>
/// 戦いの途中で目の前に出す「枠」の遊び方の案内(ステージ2のチュートリアル)
/// 操作の案内(TutorialHints)と同じ見た目・位置で、画面の上に1つずつ出す。
/// 「枠を撃つと力がもらえる」「右下のゲージがなくなるまで力が続く」「選ばなかった枠の力は敵に付く」の3つを、その場面になったときに出す。
/// 枠を選ばずに通り過ぎることもあるため、出す順番は決めず、場面に合う案内のうち先に並べたものを出す。
/// 一度出し終えた案内は、落ちてやり直しても出し直さない(タイトルから始め直すと Reset() で最初から)。
/// </summary>
class FrameTutorialHints{
public:
	// 1フレーム分の、案内を出し分けるのに使う状況
	struct Situation{
		bool isRiding = false;          // レールを進んでプレイしている最中か
		bool isChoosing = false;        // 枠を立てていて、撃って選べる最中か
		int choosingFrameCount = 0;     // 立てている枠の数(左右に2つ並べているときは2)
		bool hasPlayerPower = false;    // プレイヤーに枠の力が付いているか
		bool hasEnemyPower = false;     // 敵に枠の力が付いているか
	};

	FrameTutorialHints();
	~FrameTutorialHints();

	// テクスチャの読み込みとスプライトの生成
	void Initialize(Engine::SpriteCommon* spriteCommon);
	// すべての案内を、まだ出していない状態に戻す(タイトルから始め直すときに呼ぶ)
	void Reset();

	/// <summary>
	/// 出す案内を決め、表示の動きを進める
	/// </summary>
	/// <param name="situation">このフレームの状況</param>
	/// <param name="deltaTime">経過時間(秒)</param>
	void Update(const Situation& situation,float deltaTime);

	// 描画処理(スプライト共通の描画前処理も含む。表示していないときは何もしない)
	void Draw();

	// 案内を出しているか(出している間は、操作の案内(TutorialHints)を重ねて出さない)
	bool IsShowing() const{ return currentHint_ != kNoHint; }

private:
	// 案内の種類(並びは、場面が重なったときに優先して出す順番)
	enum Hint{
		ShootFrame,  // 枠を撃つと、その枠の力が自分に付く
		EnemyPower,  // 選ばなかった枠の力は、敵に付く
		PowerTime,   // 右下のゲージがなくなるまで、力が続く
		HintCount
	};

	// 指定した案内を出す場面か(出し終えた案内は出さない)
	bool IsShowingScene(int hint,const Situation& situation) const;

	Engine::SpriteCommon* spriteCommon_ = nullptr;
	// 案内ごとのスプライト(並びは Hint と同じ)
	std::array<std::unique_ptr<Engine::Sprite>,HintCount> sprites_;

	// 案内ごとに、出し終えたか
	std::array<bool,HintCount> isDone_ = {};
	// 案内ごとに、これまでに出していた時間の合計(秒。時間で出し終える案内に使う)
	std::array<float,HintCount> shownDurations_ = {};

	// 今出している案内(kNoHint: 出していない)と、出し始めてからの経過時間(秒。下りてくる動きに使う)・濃さ(0〜1)
	int currentHint_ = kNoHint;
	float shownTimer_ = 0.0f;
	float alpha_ = 0.0f;
	// 消えていく案内(前に出していた案内。薄くしている間だけ描く)と、その濃さ
	int fadingHint_ = kNoHint;
	float fadingAlpha_ = 0.0f;
	// 前の案内が消えてから次の案内を出すまで待つ時間(秒)
	float nextDelayTimer_ = 0.0f;

	// 案内が無いことを表す番号
	static constexpr int kNoHint = -1;
	// 左右に2つ並べた枠のときに、選ばなかった枠の力の案内を出す、枠の数
	static constexpr int kChoiceFrameCount = 2;
	// 選ばなかった枠の力の案内・力が続く案内を、出し終えるまでの時間(秒)
	static constexpr float kEnemyPowerShowDuration = 5.0f;
	static constexpr float kPowerTimeShowDuration = 4.0f;
	// 前の案内が消えてから次の案内を出すまでの時間(秒)
	static constexpr float kNextHintDelay = 0.4f;
	// 濃くなる時間・薄くなって消える時間(秒)
	static constexpr float kFadeInDuration = 0.2f;
	static constexpr float kFadeOutDuration = 0.3f;
	// 出し始めに上から下りてくる距離(ピクセル)と、下りきるまでの時間(秒)
	static constexpr float kDropDistance = 24.0f;
	static constexpr float kDropDuration = 0.3f;
	// 画像の大きさ(ピクセル)。操作の案内と同じく、生成した画像(1200 × 120)を縮めて表示する
	static constexpr Engine::Vector2 kSize = {720.0f, 72.0f};
	// 画面上の位置(画面の幅・高さに対する割合。操作の案内と同じ位置)
	static constexpr float kCenterXRate = 0.5f;
	static constexpr float kHeightRate = 0.13f;
	// 画像の中心を基準点にする
	static constexpr Engine::Vector2 kCenterAnchor = {0.5f, 0.5f};
};
