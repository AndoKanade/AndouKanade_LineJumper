#pragma once

namespace Engine{
	class SkinCluster;
}

#include "ModelCommon.h"
#include <string>
#include <vector>
#include <cstdint>
#include <d3d12.h>
#include <wrl.h>
#include <map>
#include "MyMath.h"
#include "Skeleton.h"
#include <assimp/scene.h>

struct aiNode;

namespace Engine{

class Model{
public:
	// 頂点データ
	struct VertexData{
		Vector4 position;
		Vector2 texcoord;
		Vector3 normal;
		Vector4 weight;
		int32_t index[4];
	};

	// マテリアル読み込みデータ
	struct MaterialData{
		std::string textureFilePath;
		uint32_t textureIndex = 0;
	};

	struct VertexWeightData{
		float weight;
		uint32_t vertexIndex;
	};
	struct JointWeightData{
		Matrix4x4 inverseBindPoseMatrix;
		std::vector<VertexWeightData> vertexWeights;
	};

	// モデルデータ全体
	struct ModelData{
		std::vector<VertexData> vertices;
		std::vector<uint32_t> indices;
		MaterialData material;
		Node rootNode;
		std::map<std::string,JointWeightData> skinClusterData;
	};

	// マテリアル定数バッファ
	struct Material{
		Vector4 color;
		int32_t enableLighting;
		// テクスチャのアルファがこの値以下のピクセルは描画しない(半透明にしたいものは0にする)
		float alphaCutoff;
		float padding[2];
		Matrix4x4 uvTransform;
		float shininess;
		float environmentCoefficient;
		// 鏡面反射をBlinn-Phongで求めるか(0ならPhong。シェーダー側にあった項目に合わせて持つ)
		int32_t useBlinnPhong;
		// カメラからの距離がdistanceFadeStartからdistanceFadeEndまでの間で、色を背景の空の色へ少しずつ近づける
		// (遠くの物の切れ目を空に溶け込ませて見えなくするため。End <= Startのときは近づけない)
		float distanceFadeStart;
		float distanceFadeEnd;
		// 現れる演出の見せ方(RevealStyle の番号。None のときはふつうに描く)
		int32_t revealStyle;
		// 現れる演出の進み具合(0: まったく見えない 〜 1: すべて見える)
		float revealProgress;
		// 現れる演出をかける範囲の、下端のワールドの高さと、上端までの高さ(しまの位置・境界線の位置をモデルに合わせるのに使う)
		float revealBottom;
		float revealHeight;
	};

	// 現れる演出の見せ方(シェーダーの Object3d.PS.hlsl と同じ番号にする)
	enum class RevealStyle : int32_t{
		None = 0,    // ふつうに描く
		Stripes = 1, // 細い横じまだけ見えている状態から、しまが太くなってすき間が埋まっていく
		Sweep = 2,   // 光る境界線が下から上へ通り、線より下だけ見える
	};

	// アルファテストの既定のしきい値(半分以上透けているピクセルは描画しない)
	static constexpr float kDefaultAlphaCutoff = 0.5f;
	// 描画するインデックスの数に指定すると、開始位置からモデルの最後のインデックスまでを描く
	static constexpr uint32_t kDrawAllIndices = UINT32_MAX;

	// 当たり判定用の境界球(モデルの全頂点を包む球)
	struct BoundingSphere{
		Vector3 center = {0.0f, 0.0f, 0.0f}; // 球の中心座標
		float radius = 0.0f;                 // 球の半径

		// 球同士が重なっているかどうか(中心間距離が半径の和以下なら重なっている)
		// 平方根の計算を避けるため、距離の2乗と半径の和の2乗で比較する
		bool IsHit(const BoundingSphere& other) const{
			Vector3 diff = center - other.center;
			float radiusSum = radius + other.radius;
			return Dot(diff,diff) <= radiusSum * radiusSum;
		}
	};

public:
	// 初期化
	void Initialize(ModelCommon* modelCommon,const std::string& directoryPath,const std::string& filename);
	// ファイルを読まずに、コードで作った頂点・インデックスから初期化する(テクスチャはdata.material.textureFilePathのものを使う)
	void Initialize(ModelCommon* modelCommon,ModelData data);

	// 描画(startIndexから indexCount 個のインデックスだけを描く。既定はモデル全体)
	void Draw(uint32_t skyboxTextureIndex,D3D12_GPU_VIRTUAL_ADDRESS cameraAddress,SkinCluster* skinCluster = nullptr,uint32_t startIndex = 0,uint32_t indexCount = kDrawAllIndices);
	// 同じモデルを instanceCount 個まとめて1回の命令で描く(1つずつの位置・向き・色はシェーダー側で SV_InstanceID から求める)
	// ルートシグネチャ・パイプライン・定数などは呼ぶ側で設定しておく
	void DrawInstanced(uint32_t instanceCount);
	// テクスチャのセット
	void SetTexture(const std::string& textureFilePath);

	/// <summary>
	/// 頂点バッファの中身を書き換える(頂点を動かすアニメーション用)
	/// 頂点数は読み込み時と同じであること。インデックスは変わらない前提
	/// </summary>
	/// <param name="vertices">書き込む頂点データ</param>
	void UpdateVertices(const std::vector<VertexData>& vertices);

	// RootNodeの取得
	const Node& GetRootNode() const{ return modelData.rootNode; }

	// .mtlファイルの読み込み
	static MaterialData LoadMaterialTemplateFile(const std::string& directoryPath,const std::string& filename);

	// .objファイルの読み込み
	static ModelData LoadModelFile(const std::string& directoryPath,const std::string& filename);

	const ModelData& GetModelData() const{ return modelData; }

	// モデル座標系での境界球を取得
	const BoundingSphere& GetBoundingSphere() const{ return boundingSphere_; }

	/// <summary>
	/// 境界球を、指定した位置・拡大率でワールド座標系に置いたときの球を取得する
	/// 回転は考慮しないため、球のモデルなど回転しても形が変わらないもの向け
	/// </summary>
	/// <param name="translate">ワールド座標</param>
	/// <param name="scale">拡大率(全軸共通)</param>
	BoundingSphere GetBoundingSphere(const Vector3& translate,float scale) const{
		return {translate + boundingSphere_.center * scale, boundingSphere_.radius * scale};
	}

private:
	// 全頂点を包む境界球を計算する(読み込み時に一度だけ行う)
	void CalculateBoundingSphere();

	// 頂点バッファの作成
	void CreateVertexData();

	// インデックスバッファの作成
	void CreateIndexData();

	// マテリアルバッファの作成
	void CreateMaterialData();

	// Assimpのノードを読み込む
	static Node ReadNode(aiNode* node);

private:
	// 共通リソースへのポインタ
	ModelCommon* modelCommon_ = nullptr;

	// CPU側のモデルデータ
	ModelData modelData;

	// モデル座標系での境界球(当たり判定用)
	BoundingSphere boundingSphere_;

	// 頂点バッファ関連リソース
	Microsoft::WRL::ComPtr<ID3D12Resource> vertexResource;
	D3D12_VERTEX_BUFFER_VIEW vertexBufferView{};
	VertexData* vertexData = nullptr;

	// インデックスバッファ関連リソース
	Microsoft::WRL::ComPtr<ID3D12Resource> indexResource;
	D3D12_INDEX_BUFFER_VIEW indexBufferView{};

	// マテリアルバッファ関連リソース
	Microsoft::WRL::ComPtr<ID3D12Resource> materialResource;
	Material* materialData = nullptr;
};

} // namespace Engine
