#pragma once

#include "MyMath.h"
#include <array>
#include <memory>
#include <string>
#include <vector>

// 前方宣言
namespace Engine{
	class Sprite;
	class SpriteCommon;
}
class ComboCounter;

/// <summary>
/// プレイ中の画面表示(HUD)
/// 左上に残機アイコン、右上に壊した的の数、その下に連鎖数の「+N」を出す。
/// 残機が減ったときは、失ったアイコンを赤く震わせてから左右の半分に割り、回しながら落として消す(割れた後の場所は暗いアイコンになる)。
/// ImGui を使わずスプライトで描くため、Release 構成でも表示される。
/// </summary>
class StageHUD{
public:
	StageHUD();
	~StageHUD();

	// テクスチャの読み込みとスプライトの生成
	void Initialize(Engine::SpriteCommon* spriteCommon);

	/// <summary>
	/// 表示内容の更新
	/// </summary>
	/// <param name="lives">今の残機</param>
	/// <param name="maxLives">残機の最大値</param>
	/// <param name="destroyedCount">壊した的の数</param>
	/// <param name="totalCount">配置されている的の総数</param>
	/// <param name="combo">連鎖数</param>
	/// <param name="canPlayLifeLoss">残機が減ったときの割れる動きを始めてよいか(暗転で画面が隠れている間は false にして、見えるようになってから割る)</param>
	/// <param name="deltaTime">経過時間(秒。割れる動きを進めるのに使う)</param>
	void Update(int lives,int maxLives,int destroyedCount,int totalCount,const ComboCounter& combo,bool canPlayLifeLoss,float deltaTime);

	// 描画処理(スプライト共通の描画前処理も含む)
	void Draw();

private:
	/// <summary>
	/// 数字の文字列を、数字用スプライトを並べて配置する
	/// </summary>
	/// <param name="text">表示する文字列(0〜9, +, / のみ)</param>
	/// <param name="center">文字列全体の中心の画面座標</param>
	/// <param name="charHeight">1文字の高さ(ピクセル)</param>
	/// <param name="color">文字の色</param>
	void LayoutText(const std::string& text,const Engine::Vector2& center,float charHeight,const Engine::Vector4& color);

	/// <summary>
	/// 残機アイコンの見た目を決める(残っている・失った・割れている最中)
	/// </summary>
	/// <param name="deltaTime">経過時間(秒)</param>
	void UpdateLifeIcons(float deltaTime);

	Engine::SpriteCommon* spriteCommon_ = nullptr;

	// 残機アイコン(残機の最大値の数だけ並べる)
	std::vector<std::unique_ptr<Engine::Sprite>> lifeIcons_;
	// 割れた残機アイコンの左半分・右半分
	std::array<std::unique_ptr<Engine::Sprite>,2> lifeCrackHalves_;
	// 残っているとして明るく出している残機の数(-1: まだ出していない)
	// 残機が減っても、割れる動きを始めるまではこちらを減らさず、明るいまま出しておく
	int shownLives_ = -1;
	// 割れている最中の残機アイコンの番号(-1: 割れていない)と、割れ始めてからの経過時間(秒)
	int crackingLifeIndex_ = -1;
	float lifeCrackTimer_ = 0.0f;
	// 壊した的の数の下地
	std::unique_ptr<Engine::Sprite> counterPanel_;
	// 壊した的の数の横に置く標的のアイコン
	std::unique_ptr<Engine::Sprite> targetIcon_;
	// 連鎖数の吹き出し
	std::unique_ptr<Engine::Sprite> comboBubble_;
	// 数字用のスプライト(使い回す。表示する文字数ぶんだけ使う)
	std::vector<std::unique_ptr<Engine::Sprite>> digitSprites_;
	// このフレームで使った数字用スプライトの数
	size_t usedDigitCount_ = 0;
	// 連鎖数の吹き出しを表示するかどうか
	bool isComboVisible_ = false;

	// 数字のテクスチャの1文字分の大きさ(ピクセル)
	static constexpr Engine::Vector2 kGlyphSize = {64.0f, 80.0f};
	// 数字のテクスチャで、0〜9の後に並んでいる記号の番号
	static constexpr int kGlyphPlusIndex = 10;
	static constexpr int kGlyphSlashIndex = 11;
	// 文字の間隔(1文字の幅に対する割合。縁取りの分だけ詰めて並べる)
	static constexpr float kCharSpacingRate = 0.78f;
	// 数字用スプライトの数(壊した数の「000/000」と連鎖数の「+000」が入る数)
	static constexpr size_t kMaxDigitCount = 12;

	// 画面の端からの余白(ピクセル)
	static constexpr float kScreenMargin = 32.0f;
	// 残機アイコンの大きさと間隔(ピクセル)
	static constexpr float kLifeIconSize = 52.0f;
	static constexpr float kLifeIconSpacing = 58.0f;
	// 減った残機のアイコンの色(暗く半透明にする)
	static constexpr Engine::Vector4 kLostLifeColor = {0.3f, 0.3f, 0.35f, 0.5f};
	// 残機のアイコンのテクスチャの大きさ(ピクセル。左右の半分を切り出すのに使う)
	static constexpr Engine::Vector2 kLifeIconTextureSize = {64.0f, 64.0f};
	// 残機を失ったとき、割れる前に赤く震わせる時間(秒)・震える幅(ピクセル)・震える速さ(1秒あたりの位相の進み、ラジアン)・色
	static constexpr float kLifeCrackShakeTime = 0.25f;
	static constexpr float kLifeCrackShakeWidth = 4.0f;
	static constexpr float kLifeCrackShakeSpeed = 90.0f;
	static constexpr Engine::Vector4 kLifeCrackShakeColor = {1.0f, 0.35f, 0.3f, 1.0f};
	// 割れた半分を飛ばす時間(秒。震わせた後から数える)
	static constexpr float kLifeCrackFallTime = 0.6f;
	// 割れた半分が左右へ離れていく速さ・最初に上へ跳ねる速さ・下へ落とす重力(ピクセル/秒、ピクセル/秒の2乗)
	static constexpr float kLifeCrackSideSpeed = 70.0f;
	static constexpr float kLifeCrackUpSpeed = 120.0f;
	static constexpr float kLifeCrackGravity = 900.0f;
	// 割れた半分の回る速さ(ラジアン/秒。左半分は左回り、右半分は右回り)
	static constexpr float kLifeCrackSpinSpeed = 4.0f;
	// 下地の大きさ(ピクセル)
	static constexpr Engine::Vector2 kPanelSize = {256.0f, 80.0f};
	// 下地の中での標的アイコンの大きさと、左端からの位置(ピクセル)
	static constexpr float kTargetIconSize = 52.0f;
	static constexpr float kTargetIconOffsetX = 44.0f;
	// 下地の中での数字の中心の、左端からの位置と文字の高さ(ピクセル)
	static constexpr float kCounterTextOffsetX = 156.0f;
	static constexpr float kCounterCharHeight = 52.0f;
	// 吹き出しの大きさと、下地からの縦の間隔(ピクセル)
	static constexpr Engine::Vector2 kBubbleSize = {150.0f, 75.0f};
	static constexpr float kBubbleGapY = 12.0f;
	// 吹き出しの中の文字の高さ(ピクセル)
	static constexpr float kComboCharHeight = 48.0f;
	// 連鎖数が増えた瞬間に吹き出しを大きくする割合(1 + この値の倍率まで弾む)
	static constexpr float kComboPopScale = 0.35f;
	// 途切れる直前に薄くし始める、残り時間の割合
	static constexpr float kComboFadeStartRate = 0.3f;
	// 白(通常の文字・アイコンの色)
	static constexpr Engine::Vector4 kWhite = {1.0f, 1.0f, 1.0f, 1.0f};
	// 中心を基準点にするためのアンカー
	static constexpr Engine::Vector2 kCenterAnchor = {0.5f, 0.5f};
};
