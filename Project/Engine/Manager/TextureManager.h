#pragma once
#include <string>
#include <vector> 
#include <unordered_map> 
#include <DirectXTex.h>
#include <wrl.h>
#include <d3d12.h>
#include <memory>

namespace Engine{

class DXCommon;
class SrvManager;

class TextureManager{
private: // 内部でのみ使用する関数・変数

	// シングルトン管理用
	static TextureManager* instance;
	TextureManager() = default;
	~TextureManager() = default;
	TextureManager(TextureManager&) = delete;
	TextureManager& operator=(TextureManager&) = delete;

	// テクスチャ1枚分のデータ構造体
	struct TextureData{
		std::string filePath;
		DirectX::TexMetadata metadata;
		Microsoft::WRL::ComPtr<ID3D12Resource> resource;
		uint32_t srvIndex;
		Microsoft::WRL::ComPtr<ID3D12Resource> intermediateResource;
		D3D12_CPU_DESCRIPTOR_HANDLE srvHandleCPU;
		D3D12_GPU_DESCRIPTOR_HANDLE srvHandleGPU;
	};

	// テクスチャデータ一覧(キーはファイルパス)
	std::unordered_map<std::string,std::unique_ptr<TextureData>> textures_;

	static uint32_t kSRVIndexTop;

	// DXCommonのポインタ
	DXCommon* dxCommon_ = nullptr;
	// SrvManagerのポインタ
	SrvManager* srvManager_ = nullptr;

public: // 公開する関数

	// シングルトン取得
	static TextureManager* GetInstance();

	// 解放処理(テクスチャの解放はFinalizeで行うため、何もしない)
	static void Destroy();

	// 初期化・終了
	void Initialize(DXCommon* dxCommon,SrvManager* srvManager);
	void Finalize();

	// テクスチャ読み込み
	void LoadTexture(const std::string& filePath);

	// テクスチャのGPUハンドルを取得
	D3D12_GPU_DESCRIPTOR_HANDLE GetSrvHandleGPU(const std::string& filePath);

	uint32_t GetSrvIndex(const std::string& filePath);

	// メタデータ取得
	const DirectX::TexMetadata& GetMetaData(const std::string& filePath);
};

} // namespace Engine
