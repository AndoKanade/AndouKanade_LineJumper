#pragma once

#include "MyMath.h"
#include "Animation.h"
#include <vector>
#include <string>
#include <optional>
#include <map>

namespace Engine{

// ノード構造体
struct Node{
	QuaternionTransform transform;
	Matrix4x4 localMatrix;
	std::string name;
	std::vector<Node> children;
};

// ジョイント構造体
struct Joint{
	QuaternionTransform transform;
	QuaternionTransform bindPoseTransform;
	Matrix4x4 localMatrix;
	Matrix4x4 skeletonSpaceMatrix;
	Matrix4x4 inverseBindPoseMatrix;
	std::string name;
	std::vector<int32_t> children;
	int32_t index;
	std::optional<int32_t> parent;
};

// スケルトンクラス
class Skeleton{
public:
	// 初期化・更新
	void Create(const Node& rootNode);
	void Update();

	// アニメーション適用
	void ApplyAnimation(const Animation& animation,float animationTime);

	// ジョイントの一覧を取得(並びはジョイントの番号と同じ)
	const std::vector<Joint>& GetJoints() const{ return joints; }
	// ジョイントの名前から番号を引く辞書を取得
	const std::map<std::string,int32_t>& GetJointMap() const{ return jointMap; }

private:
	// 内部処理
	int32_t CreateJoint(const Node& node,const std::optional<int32_t>& parent,std::vector<Joint>& joints);

	// メンバ変数
	int32_t root = 0;                        // ルートジョイントの番号
	std::map<std::string,int32_t> jointMap;  // ジョイントの名前から番号を引く辞書
	std::vector<Joint> joints;               // ジョイントの一覧(親が子より前に並ぶ)
};

} // namespace Engine
