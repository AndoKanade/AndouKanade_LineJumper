#pragma once
#include "Easing.h"

/// <summary>
/// 弾が当たるたびに体を一瞬つぶし、少し行き過ぎてから元の形に戻す、当たった手応えを見せる変形
/// 見た目の大きさに掛ける倍率だけを返す(当たり判定には使わない)。
/// 当たるたびに最初からやり直すため、連射を当て続けると体が震えて見える。
/// 雑魚敵・ゴールの的・中ボス・ボスで共通に使う。
/// </summary>
class HitPunch{
public:
	// 弾が当たった瞬間に呼び、一番つぶれた形から戻し始める
	void Start(){
		timer_ = 0.0f;
		isActive_ = true;
	}

	// 変形を止めて元の形に戻す(やり直し用)
	void Reset(){
		isActive_ = false;
	}

	// 元の形へ戻していく
	void Update(float deltaTime){
		if(!isActive_){
			return;
		}
		timer_ += deltaTime;
		if(timer_ >= kDuration){
			isActive_ = false;
		}
	}

	// 縦の大きさに掛ける倍率(当たった瞬間に一番縮み、少し伸びすぎてから1へ戻る)
	float GetHeightRate() const{ return 1.0f - GetDeformRate(); }
	// 横・奥行きの大きさに掛ける倍率(縦に縮んだ割合の半分だけ広げ、体のかさが変わって見えないようにする)
	float GetWidthRate() const{ return 1.0f + GetDeformRate() * kWidthRate; }

private:
	// 縦につぶれている割合(正: つぶれている、負: 伸びている。変形していないときは0)
	// 戻るときに少し行き過ぎてから収まり、弾むように見せる
	float GetDeformRate() const{
		if(!isActive_){
			return 0.0f;
		}
		return kSquashAmount * (1.0f - Engine::Easing::EaseOutBack(timer_ / kDuration));
	}

	// 当たってからの経過時間(秒)
	float timer_ = 0.0f;
	// 変形している最中か
	bool isActive_ = false;

	// 元の形へ戻るまでの時間(秒)。連射の間隔(0.1秒)より少し長くし、当て続けると戻りきらずに震えて見えるようにする
	static constexpr float kDuration = 0.18f;
	// 当たった瞬間に縦につぶれる割合(0.15で、高さが一瞬 85% になる)
	static constexpr float kSquashAmount = 0.15f;
	// 縦に縮んだ割合に対して、横へ広げる割合
	static constexpr float kWidthRate = 0.5f;
};
