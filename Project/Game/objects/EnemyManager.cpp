#include "EnemyManager.h"
#include "Enemy.h"
#include "PlayerBulletManager.h"
#include "InkEffectManager.h"
#include "ImGuiManager.h"
#include "Editor/EnemyEditor.h"
#include <cmath>

using namespace Engine;

EnemyManager::EnemyManager() = default;
EnemyManager::~EnemyManager() = default;

// 初期化処理
void EnemyManager::Initialize(Obj3dCommon* objCommon,int initialStageIndex){
	objCommon_ = objCommon;

	// 敵の配置エディターの生成と初期化(保存済みJSONがあればここで読み込まれる)
	editor_ = std::make_unique<EnemyEditor>();
	editor_->Initialize(initialStageIndex);

	// 配置エディターの内容をシーンの敵リストへ反映する
	SyncFromEditor();
}

// 配置エディターの更新(配置モード中のドラッグ移動もここで処理される)
void EnemyManager::UpdateEditor(){
	if(!editor_){
		return;
	}

	editor_->Update();
	// 編集結果(追加・削除・ドラッグ移動・パラメータ変更)をシーンの敵リストへ反映する
	SyncFromEditor();
}

// 編集・プレイするステージを切り替える
void EnemyManager::SetStageIndex(int stageIndex){
	if(!editor_){
		return;
	}

	editor_->SetStageIndex(stageIndex);
	// 敵のリストを切り替えた先のステージの配置に合わせ、前のステージで減らした体力を持ち越さないよう、すべて初期状態に戻す
	SyncFromEditor();
	Reset();
}

// 配置エディターの内容を敵のリストに反映する
// 的と同じく、体数が変わったときだけ敵の実体を生成・削除し、毎フレームの生成を避ける
void EnemyManager::SyncFromEditor(){
	if(!editor_){
		return;
	}

	size_t editorCount = static_cast<size_t>(editor_->GetEnemyCount());

	// 足りない分の敵を生成する(生成時のみモデル・弾の初期化を行う)
	while(enemies_.size() < editorCount){
		EnemyEditor::EnemyPoint point = editor_->GetEnemyPoint(static_cast<int>(enemies_.size()));

		auto enemy = std::make_unique<Enemy>();
		enemy->Initialize(objCommon_,point.position,point.patrolDirection,point.maxHp);
		// 後から生成した敵の弾にも、軌跡の粒を出させる
		enemy->SetInkEffect(inkEffect_);
		enemies_.push_back(std::move(enemy));
	}

	// 多すぎる分の敵を末尾から削除する
	while(enemies_.size() > editorCount){
		enemies_.pop_back();
	}

	// 座標・往復方向・体力をエディターの配置内容で上書きする
	for(size_t i = 0; i < enemies_.size(); ++i){
		EnemyEditor::EnemyPoint point = editor_->GetEnemyPoint(static_cast<int>(i));
		enemies_[i]->SetBasePosition(point.position);
		enemies_[i]->SetPatrolDirection(point.patrolDirection);
		enemies_[i]->SetMaxHp(point.maxHp);
	}
}

// 弾が当たったときの火花と、敵が撃った弾の軌跡を出す演出を設定する
// すでに生成してある敵の弾にも渡す(これより後に生成する敵には、生成したときに渡す)
void EnemyManager::SetInkEffect(InkEffectManager* inkEffect){
	inkEffect_ = inkEffect;
	for(auto& enemy : enemies_){
		enemy->SetInkEffect(inkEffect);
	}
}

// 全ての敵の更新
// 固定パターンでの往復移動とプレイヤー検知による向きの変更を行う
void EnemyManager::Update(const Vector3& playerPosition,float deltaTime){
	for(auto& enemy : enemies_){
		enemy->Update(playerPosition,deltaTime);
	}
}

// 全ての敵の弾とプレイヤーの当たり判定
// 複数の敵が同時に撃っていても、当たった弾はすべて消すためここでは合計だけ数える
int EnemyManager::CheckHitToPlayer(const Model::BoundingSphere& playerSphere){
	int hitCount = 0;
	for(auto& enemy : enemies_){
		hitCount += enemy->CheckHitToPlayer(playerSphere);
	}
	return hitCount;
}

// 雑魚敵への被弾判定
// 的と同じく、敵と生存している弾の境界球が重なっていればヒットとする
// 敵には体力があるため、1発で撃破せず体力を減らし、0になったときだけ撃破される
void EnemyManager::CheckHitByBullets(PlayerBulletManager& bullets){
	for(auto& enemy : enemies_){
		if(!enemy->IsAlive()) continue;

		// 敵の境界球は弾ごとに変わらないため、弾の判定の前に一度だけ求める
		if(bullets.CheckHit(enemy->GetHitSphere())){
			ApplyDamage(*enemy,bullets.ConsumeHitDamage());
		}
	}
}

// 前に呼んでから、敵を倒したか
bool EnemyManager::ConsumeDefeated(){
	const bool hasDefeated = hasDefeatedEnemy_;
	hasDefeatedEnemy_ = false;
	return hasDefeated;
}

// 敵の体力を減らし、当たったところに火花を出す
// 倒したときは、体の中心から敵の色の破片・敵のインクのしぶき・閃光を飛び散らせ、消えるだけにならないようにする
void EnemyManager::ApplyDamage(Enemy& enemy,int damage){
	// 被弾位置に火花パーティクルを発生させ、当たったことを見た目で分かるようにする
	if(inkEffect_){
		inkEffect_->EmitSpark(enemy.GetPosition());
	}
	if(enemy.TakeDamage(damage)){
		if(inkEffect_){
			inkEffect_->EmitEnemyBreak(enemy.GetHitSphere().center);
		}
		hasDefeatedEnemy_ = true;
	}
}

// 指定した番号の敵が生きているか
bool EnemyManager::IsEnemyAlive(int index) const{
	return index >= 0 && index < GetEnemyCount() && enemies_[index]->IsAlive();
}

// 指定した番号の敵の当たり判定の球の中心を取得
Vector3 EnemyManager::GetEnemyCenter(int index) const{
	if(index < 0 || index >= GetEnemyCount()){
		return {0.0f, 0.0f, 0.0f};
	}
	return enemies_[index]->GetHitSphere().center;
}

// 指定した番号の敵の体力を減らし、当たったところに火花を出す
// メインの弾が当たったとき(CheckHitByBullets)と同じ見せ方にする
bool EnemyManager::DamageEnemy(int index,int damage){
	if(!IsEnemyAlive(index)){
		return false;
	}
	ApplyDamage(*enemies_[index],damage);
	return true;
}

// レティクルの方向が当たり判定の球を通る敵のうち、カメラに一番近いものを探す
bool EnemyManager::FindAimedEnemy(const Vector3& cameraPosition,const Vector3& cameraForward,float minDistance,Vector3& outPosition,float& outDistance) const{
	bool isFound = false;
	for(const auto& enemy : enemies_){
		if(!enemy->IsAlive()) continue;

		// 球の中心からカメラの前方の線へ下ろした垂線の足までの距離
		// 下限より手前の敵(カメラとプレイヤーの間にいる敵など)は、手元から撃つと後ろへ飛んでしまうため狙わない
		const Model::BoundingSphere sphere = enemy->GetHitSphere();
		const Vector3 toCenter = sphere.center - cameraPosition;
		const float alongDistance = Dot(toCenter,cameraForward);
		if(alongDistance < minDistance) continue;

		// 線と球の中心の距離が半径以内なら、線が球を通っている(平方のまま比べて平方根を省く)
		const float distanceSquaredToLine = Dot(toCenter,toCenter) - alongDistance * alongDistance;
		if(distanceSquaredToLine > sphere.radius * sphere.radius) continue;

		// 狙えている敵のうち、手前にいるものを優先する
		if(!isFound || alongDistance < outDistance){
			outPosition = sphere.center;
			outDistance = alongDistance;
			isFound = true;
		}
	}
	return isFound;
}

// レティクルの方向から決めた角度の内側にいる敵のうち、レティクルに一番近いものを探す
// なす角は余弦のまま比べ(余弦が大きいほど角度が小さい)、逆三角関数を省く
bool EnemyManager::FindAimAssistTarget(const Vector3& cameraPosition,const Vector3& cameraForward,float maxAngle,float maxDistance,Vector3& outPosition) const{
	const float minCos = std::cos(maxAngle);
	float bestCos = minCos;
	bool isFound = false;
	for(const auto& enemy : enemies_){
		if(!enemy->IsAlive()) continue;

		const Vector3 center = enemy->GetHitSphere().center;
		const Vector3 toCenter = center - cameraPosition;
		const float distance = Length(toCenter);
		if(distance <= 0.0f || distance > maxDistance) continue;

		const float cosAngle = Dot(toCenter,cameraForward) / distance;
		if(cosAngle < bestCos) continue;

		bestCos = cosAngle;
		outPosition = center;
		isFound = true;
	}
	return isFound;
}

// 全ての敵に、枠の力が付いているかを設定する
void EnemyManager::SetPowerColor(bool hasPower,const Vector4& powerColor){
	for(auto& enemy : enemies_){
		enemy->SetPowerColor(hasPower,powerColor);
	}
}

// 生きている敵それぞれに、枠の力が付いた瞬間の演出を出す
int EnemyManager::EmitPowerUpEffects(const Vector4& powerColor){
	if(!inkEffect_){
		return 0;
	}
	int emittedCount = 0;
	for(const auto& enemy : enemies_){
		if(!enemy->IsAlive()) continue;
		inkEffect_->EmitPowerUp(enemy->GetHitSphere().center,powerColor);
		++emittedCount;
	}
	return emittedCount;
}

// 全ての敵を初期状態に戻す
void EnemyManager::Reset(){
	for(auto& enemy : enemies_){
		enemy->Reset();
	}
	hasDefeatedEnemy_ = false;
}

// 全ての敵を描画する
void EnemyManager::Draw(){
	for(auto& enemy : enemies_){
		enemy->Draw();
	}
}

#ifdef USE_IMGUI
// 雑魚敵のデバッグ表示(配置エディターで複数体置けるため、体ごとに体力も表示する)
void EnemyManager::ShowDebugInfo() const{
	// 生存数と敵弾の総数は、体ごとの表示と同じループでまとめて数える
	int aliveEnemyCount = 0;
	int enemyBulletCount = 0;
	for(const auto& enemy : enemies_){
		if(enemy->IsAlive()){
			++aliveEnemyCount;
		}
		enemyBulletCount += enemy->GetActiveBulletCount();
	}

	ImGui::Text("Enemies: %d (Alive %d)",static_cast<int>(enemies_.size()),aliveEnemyCount);
	ImGui::Text("Enemy Bullets: %d",enemyBulletCount);

	for(size_t i = 0; i < enemies_.size(); ++i){
		ImGui::Text("Enemy %d HP: %d / %d  Detecting: %s",
			static_cast<int>(i),
			enemies_[i]->GetHp(),
			enemies_[i]->GetMaxHp(),
			enemies_[i]->IsDetectingPlayer()?"true":"false");
	}
}
#endif
