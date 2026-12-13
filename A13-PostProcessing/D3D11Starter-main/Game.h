#pragma once

#include <d3d11.h>
#include <wrl/client.h>
#include <vector>
#include <memory>
#include "Mesh.h"
#include "GameEntity.h"
#include "Camera.h"
#include "Material.h"
#include <WICTextureLoader.h>
#include "Lights.h"
#include "Sky.h"

class Game
{
public:
	// Basic OOP setup
	Game();
	~Game();
	Game(const Game&) = delete; // Remove copy constructor
	Game& operator=(const Game&) = delete; // Remove copy-assignment operator

	// Primary functions
	void Update(float deltaTime, float totalTime);
	void ImGuiUpdate(float deltaTime);
	void Draw(float deltaTime, float totalTime);
	void OnResize();
	void CreatePostProcessResources();

	// Vertex and pixel shaders helper functions
	Microsoft::WRL::ComPtr<ID3D11VertexShader> LoadVertexShader(const std::wstring filePath);
	Microsoft::WRL::ComPtr<ID3D11PixelShader> LoadPixelShader(const std::wstring filePath);

private:
	// Initialization helper methods - feel free to customize, combine, remove, etc.
	void CreateGeometry();

	// Note the usage of ComPtr below
	//  - This is a smart pointer for objects that abide by the
	//     Component Object Model, which DirectX objects do
	//  - More info here: https://github.com/Microsoft/DirectXTK/wiki/ComPtr

	// Buffers to hold actual geometry data
	Microsoft::WRL::ComPtr<ID3D11Buffer> vertexBuffer;
	Microsoft::WRL::ComPtr<ID3D11Buffer> indexBuffer;

	// Shaders and shader-related constructs
	//Microsoft::WRL::ComPtr<ID3D11PixelShader> pixelShader;
	//Microsoft::WRL::ComPtr<ID3D11VertexShader> vertexShader;
	Microsoft::WRL::ComPtr<ID3D11InputLayout> inputLayout;

	// Assignment Variables (not sure if putting them here is the best practice, its been a hot minute since I've done c++)
	//XMFLOAT4 color(0.0f, 0.0f, 0.0f, 0.0f);		// Color picker value
	bool showDemoWindow = false;				// Demo window toggle
	bool isChecked = false;						// Boolean for checkbox widget
	float dragFloatValue = 0.0;					// Drag float widget value
	float floatInputValue = 0.0;				// Float input widget value

	// Color and Vector
	float color[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
	float offset[3] = { 0.0f, 0.0f, 0.0f };
	DirectX::XMFLOAT4 ambientColor = DirectX::XMFLOAT4(0.345f, 0.2f, 0.368f, 1.0f);

	// Mesh storage vector
	std::vector<std::shared_ptr<Mesh>> meshes;
	std::vector<std::shared_ptr<GameEntity>> gameEntities;

	// Camera
	std::vector<std::shared_ptr<Camera>> cameras;
	int activeCameraNum;
	//std::shared_ptr<Camera> camera;

	// Light struct
	Light sceneLights[5];
	//Light directionalLight1;

	// Sky
	std::shared_ptr<Sky> sky;

	// Shadowmap items
	Microsoft::WRL::ComPtr<ID3D11VertexShader> shadowVS;
	Microsoft::WRL::ComPtr<ID3D11DepthStencilView> shadowDSV;
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> shadowSRV;
	Microsoft::WRL::ComPtr<ID3D11RasterizerState> shadowRasterizer;
	Microsoft::WRL::ComPtr<ID3D11SamplerState> shadowSampler;
	DirectX::XMFLOAT4X4 lightViewMatrix;
	DirectX::XMFLOAT4X4 lightProjectionMatrix;
	int shadowMapResolution = 1024; // should be a power of 2

	// Post processing items
	Microsoft::WRL::ComPtr<ID3D11SamplerState> ppSampler;
	Microsoft::WRL::ComPtr<ID3D11VertexShader> ppVS;
	Microsoft::WRL::ComPtr<ID3D11PixelShader> ppPS;
	Microsoft::WRL::ComPtr<ID3D11RenderTargetView> ppRTV;
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> ppSRV;
	int blurAmount = 1;
	Microsoft::WRL::ComPtr<ID3D11PixelShader> chromaticAberration;
	Microsoft::WRL::ComPtr<ID3D11RenderTargetView> ppRTV2;
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> ppSRV2;
};

