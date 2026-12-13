#include "Game.h"
#include "Graphics.h"
#include "Vertex.h"
#include "Input.h"
#include "PathHelpers.h"
#include "Window.h"
#include "Mesh.h"
#include "BufferStructs.h"

#include <DirectXMath.h>
#include <vector>
#include <string>
#include <numbers>

// This code assumes files are in "ImGui" subfolder!
// Adjust as necessary for your own folder structure and project setup
#include "ImGui/imgui.h"
#include "ImGui/imgui_impl_dx11.h"
#include "ImGui/imgui_impl_win32.h"

// Needed for a helper function to load pre-compiled shader files
#pragma comment(lib, "d3dcompiler.lib")
#include <d3dcompiler.h>

// For the DirectX Math library
using namespace DirectX;

// --------------------------------------------------------
// The constructor is called after the window and graphics API
// are initialized but before the game loop begins
// --------------------------------------------------------
Game::Game()
{
	// Create geometry
	CreateGeometry();

	// Initialize ImGui itself & platform/renderer backends
	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGui_ImplWin32_Init(Window::Handle());
	ImGui_ImplDX11_Init(Graphics::Device.Get(), Graphics::Context.Get());

	// Pick a style (uncomment one of these 3)
	ImGui::StyleColorsDark();
	//ImGui::StyleColorsLight();
	//ImGui::StyleColorsClassic()

	// Set initial graphics API state
	//  - These settings persist until we change them
	//  - Some of these, like the primitive topology & input layout, probably won't change
	//  - Others, like setting shaders, will need to be moved elsewhere later
	{
		// Tell the input assembler (IA) stage of the pipeline what kind of
		// geometric primitives (points, lines or triangles) we want to draw.  
		// Essentially: "What kind of shape should the GPU draw with our vertices?"
		Graphics::Context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

		// Ensure the pipeline knows how to interpret all the numbers stored in
		// the vertex buffer. For this course, all of your vertices will probably
		// have the same layout, so we can just set this once at startup.
		Graphics::Context->IASetInputLayout(inputLayout.Get());
	}

	// Setup cameras
	cameras.push_back(std::make_shared<Camera>(Window::AspectRatio(), 0.25f, DirectX::XMFLOAT3(-0.5,0,-20)));
	cameras.push_back(std::make_shared<Camera>(Window::AspectRatio(), 0.50f, DirectX::XMFLOAT3(0.5, 0, -20)));
	activeCameraNum = 0;

	// Setup lights
	// The Sun
	Light directionalLight1 = {};
	directionalLight1.Type = LIGHT_TYPE_DIRECTIONAL;
	directionalLight1.Direction = DirectX::XMFLOAT3(0.0f, -1.0f, -1.0f);
	directionalLight1.Color = DirectX::XMFLOAT3(1.0f, 1.0f, 1.0f);
	directionalLight1.Intensity = 1.0f;
	directionalLight1.CastShadows = true;

	Light directionalLight2 = {};
	directionalLight2.Type = LIGHT_TYPE_DIRECTIONAL;
	directionalLight2.Direction = DirectX::XMFLOAT3(-1.0f, 0.0f, 0.0f);
	directionalLight2.Color = DirectX::XMFLOAT3(1.0f, 0.2f, 0.2f);
	directionalLight2.Intensity = 0.5f;
	directionalLight2.CastShadows = false;

	Light pointLight1 = {};
	pointLight1.Type = LIGHT_TYPE_POINT;
	pointLight1.Position = DirectX::XMFLOAT3(0.0f, 1.0f, 0.0f);
	pointLight1.Color = DirectX::XMFLOAT3(1.0f, 1.0f, 1.0f);
	pointLight1.Intensity = 1.0f;
	pointLight1.Range = 20.0f;
	pointLight1.CastShadows = false;

	Light pointLight2 = {};
	pointLight2.Type = LIGHT_TYPE_POINT;
	pointLight2.Position = DirectX::XMFLOAT3(9.0f, 1.0f, 0.0f);
	pointLight2.Color = DirectX::XMFLOAT3(1.0f, 1.0f, 1.0f);
	pointLight2.Intensity = 1.0f;
	pointLight2.Range = 1.0f;
	pointLight2.CastShadows = false;

	Light spotLight1 = {};
	spotLight1.Type = LIGHT_TYPE_SPOT;
	spotLight1.Position = DirectX::XMFLOAT3(3.0f, 2.0f, 0.0f);
	spotLight1.Direction = DirectX::XMFLOAT3(0.0f, -1.0f, 0.0f);
	spotLight1.SpotInnerAngle = DirectX::XMConvertToRadians(20.0f);
	spotLight1.SpotOuterAngle = DirectX::XMConvertToRadians(30.0f);
	spotLight1.Color = DirectX::XMFLOAT3(0.2f, 1.0f, 0.2f);
	spotLight1.Intensity = 1.0f;
	spotLight1.Range = 10.0f;
	spotLight1.CastShadows = false;

	sceneLights[0] = directionalLight1;
	sceneLights[1] = directionalLight2;
	sceneLights[2] = pointLight1;
	sceneLights[3] = pointLight2;
	sceneLights[4] = spotLight1;

	// Shadow map texture
	D3D11_TEXTURE2D_DESC shadowDesc = {};
	shadowDesc.Width = shadowMapResolution;
	shadowDesc.Height = shadowMapResolution;
	shadowDesc.ArraySize = 1;
	shadowDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
	shadowDesc.CPUAccessFlags = 0;
	shadowDesc.Format = DXGI_FORMAT_R32_TYPELESS;
	shadowDesc.MipLevels = 1;
	shadowDesc.MiscFlags = 0;
	shadowDesc.SampleDesc.Count = 1;
	shadowDesc.SampleDesc.Quality = 0;
	shadowDesc.Usage = D3D11_USAGE_DEFAULT;
	Microsoft::WRL::ComPtr<ID3D11Texture2D> shadowTexture;
	Graphics::Device->CreateTexture2D(&shadowDesc, 0, shadowTexture.GetAddressOf());

	// Depth stencil view
	D3D11_DEPTH_STENCIL_VIEW_DESC shadowDSDesc = {};
	shadowDSDesc.Format = DXGI_FORMAT_D32_FLOAT;
	shadowDSDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
	shadowDSDesc.Texture2D.MipSlice = 0;
	Graphics::Device->CreateDepthStencilView(
		shadowTexture.Get(),
		&shadowDSDesc,
		shadowDSV.GetAddressOf()
	);

	// Shadowmap SRV
	D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
	srvDesc.Format = DXGI_FORMAT_R32_FLOAT;
	srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
	srvDesc.Texture2D.MipLevels = 1;
	srvDesc.Texture2D.MostDetailedMip = 0;
	Graphics::Device->CreateShaderResourceView(
		shadowTexture.Get(),
		&srvDesc,
		shadowSRV.GetAddressOf()
	);

	// Light view matrix (initial value)
	// got a little stuck here so referenced demo on github
	// https://github.com/vixorien/ggp-demos/blob/main/GGP/14%20-%20Shadow%20Mapping/Game.cpp
	// might need to adjust to be non diagonal direction
	DirectX::XMMATRIX lightView = XMMatrixLookToLH(
		DirectX::XMLoadFloat3(&sceneLights[0].Direction) * DirectX::XMVectorReplicate(-15.0f),
		DirectX::XMLoadFloat3(&sceneLights[0].Direction),
		//DirectX::XMVectorSet(0, 0, 0, 0),
		DirectX::XMVectorSet(0, 1, 0, 0)
	);
	DirectX::XMStoreFloat4x4(&lightViewMatrix, lightView);

	// Light projection matrix
	float lightProjectionSize = 20.0f;
	DirectX::XMMATRIX lightProjection = XMMatrixOrthographicLH(
		lightProjectionSize,
		lightProjectionSize,
		1.0f,
		100.0f
	);
	DirectX::XMStoreFloat4x4(&lightProjectionMatrix, lightProjection);

	// Loading shadowmap vertex shader
	shadowVS = LoadVertexShader(L"ShadowMapVS.cso");

	// Shadow Rasterizer
	D3D11_RASTERIZER_DESC shadowRastDesc = {};
	shadowRastDesc.FillMode = D3D11_FILL_SOLID;
	shadowRastDesc.CullMode = D3D11_CULL_BACK;
	shadowRastDesc.DepthClipEnable = false;
	shadowRastDesc.DepthBias = 1000;
	shadowRastDesc.SlopeScaledDepthBias = 1.0f;
	Graphics::Device->CreateRasterizerState(&shadowRastDesc, &shadowRasterizer);

	// Shadow Sampler
	D3D11_SAMPLER_DESC shadowSampDesc = {};
	shadowSampDesc.Filter = D3D11_FILTER_COMPARISON_MIN_MAG_MIP_LINEAR;
	shadowSampDesc.ComparisonFunc = D3D11_COMPARISON_LESS;
	shadowSampDesc.AddressU = D3D11_TEXTURE_ADDRESS_BORDER;
	shadowSampDesc.AddressV = D3D11_TEXTURE_ADDRESS_BORDER;
	shadowSampDesc.AddressW = D3D11_TEXTURE_ADDRESS_BORDER;
	shadowSampDesc.BorderColor[0] = 1.0f;
	Graphics::Device->CreateSamplerState(&shadowSampDesc, &shadowSampler);

	// Post processing sampler
	D3D11_SAMPLER_DESC ppSampDesc = {};
	ppSampDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
	ppSampDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
	ppSampDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
	ppSampDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
	ppSampDesc.MaxLOD = D3D11_FLOAT32_MAX;
	Graphics::Device->CreateSamplerState(&ppSampDesc, ppSampler.GetAddressOf());

	CreatePostProcessResources();

	// Loading post processing vertex shader & ps
	ppVS = LoadVertexShader(L"FullscreenVS.cso");
	ppPS = LoadPixelShader(L"BoxBlurPS.cso");
	chromaticAberration = LoadPixelShader(L"ChromaticAberrationPS.cso");
}

// --------------------------------------------------------
// Clean up memory or objects created by this class
// 
// Note: Using smart pointers means there probably won't
//       be much to manually clean up here!
// --------------------------------------------------------
Game::~Game()
{
	ImGui_ImplDX11_Shutdown();
	ImGui_ImplWin32_Shutdown();
	ImGui::DestroyContext();
}

// --------------------------------------------------------
// Creates the geometry we're going to draw
// --------------------------------------------------------
void Game::CreateGeometry()
{
	// Create input layout for vertices
	ID3DBlob* vertexShaderBlob;
	D3DReadFileToBlob(FixPath(L"VertexShader.cso").c_str(), &vertexShaderBlob);

	D3D11_INPUT_ELEMENT_DESC inputElements[4] = {};

	// Set up the first element - a position, which is 3 float values
	inputElements[0].Format = DXGI_FORMAT_R32G32B32_FLOAT;				// Most formats are described as color channels; really it just means "Three 32-bit floats"
	inputElements[0].SemanticName = "POSITION";							// This is "POSITION" - needs to match the semantics in our vertex shader input!
	inputElements[0].AlignedByteOffset = D3D11_APPEND_ALIGNED_ELEMENT;	// How far into the vertex is this?  Assume it's after the previous element

	// Second element, uv
	inputElements[1].Format = DXGI_FORMAT_R32G32_FLOAT;			
	inputElements[1].SemanticName = "TEXCOORD";							
	inputElements[1].AlignedByteOffset = D3D11_APPEND_ALIGNED_ELEMENT;

	// Third element, normals
	inputElements[2].Format = DXGI_FORMAT_R32G32B32_FLOAT;
	inputElements[2].SemanticName = "NORMAL";							
	inputElements[2].AlignedByteOffset = D3D11_APPEND_ALIGNED_ELEMENT;

	// Fourth element, tangent
	inputElements[3].Format = DXGI_FORMAT_R32G32B32_FLOAT;
	inputElements[3].SemanticName = "TANGENT";
	inputElements[3].AlignedByteOffset = D3D11_APPEND_ALIGNED_ELEMENT;

	// Create the input layout, verifying our description against actual shader code
	Graphics::Device->CreateInputLayout(
		inputElements,							// An array of descriptions
		4,										// How many elements in that array?
		vertexShaderBlob->GetBufferPointer(),	// Pointer to the code of a shader that uses this layout
		vertexShaderBlob->GetBufferSize(),		// Size of the shader code that uses this layout
		inputLayout.GetAddressOf());			// Address of the resulting ID3D11InputLayout pointer

	// Loading vertex shader
	Microsoft::WRL::ComPtr<ID3D11VertexShader> vertexShader = LoadVertexShader(L"VertexShader.cso");

	// Loading pixel shaders
	Microsoft::WRL::ComPtr<ID3D11PixelShader> pixelShaderDefault = LoadPixelShader(L"PixelShader.cso");
	//Microsoft::WRL::ComPtr<ID3D11PixelShader> pixelShaderUV = LoadPixelShader(L"DebugUVsPS.cso");
	//Microsoft::WRL::ComPtr<ID3D11PixelShader> pixelShaderNormal = LoadPixelShader(L"DebugNormalsPS.cso");
	//Microsoft::WRL::ComPtr<ID3D11PixelShader> pixelShaderCustom = LoadPixelShader(L"CustomPS.cso");
	//Microsoft::WRL::ComPtr<ID3D11PixelShader> pixelShaderCombo = LoadPixelShader(L"TextureComboPS.cso");

	//Creating Sampler
	Microsoft::WRL::ComPtr<ID3D11SamplerState> samplerState;
	D3D11_SAMPLER_DESC sDesc = {};
	sDesc.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;
	sDesc.AddressV = D3D11_TEXTURE_ADDRESS_WRAP;
	sDesc.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
	sDesc.Filter = D3D11_FILTER_ANISOTROPIC;
	sDesc.MaxAnisotropy = 16;
	sDesc.MaxLOD = D3D11_FLOAT32_MAX;
	Graphics::Device->CreateSamplerState(&sDesc, samplerState.GetAddressOf());

	// Loading textures
	// Could do this all in one line to be efficient, breaking it up for self visual clarity
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> woodAlbedo, woodNormal, woodRoughness, woodMetal;
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> cobbleAlbedo, cobbleNormal, cobbleRoughness, cobbleMetal;
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> bronzeAlbedo, bronzeNormal, bronzeRoughness, bronzeMetal;

	// Loading wood PBR textures
	DirectX::CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Textures/wood_albedo.png").c_str(), 0, woodAlbedo.GetAddressOf());
	DirectX::CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Textures/wood_normals.png").c_str(), 0, woodNormal.GetAddressOf());
	DirectX::CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Textures/wood_roughness.png").c_str(), 0, woodRoughness.GetAddressOf());
	DirectX::CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Textures/wood_metal.png").c_str(), 0, woodMetal.GetAddressOf());

	// Loading cobblestone PBR textures
	DirectX::CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Textures/cobblestone_albedo.png").c_str(), 0, cobbleAlbedo.GetAddressOf());
	DirectX::CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Textures/cobblestone_normals.png").c_str(), 0, cobbleNormal.GetAddressOf());
	DirectX::CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Textures/cobblestone_roughness.png").c_str(), 0, cobbleRoughness.GetAddressOf());
	DirectX::CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Textures/cobblestone_metal.png").c_str(), 0, cobbleMetal.GetAddressOf());
	
	// Loading bronze PBR textures
	DirectX::CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Textures/bronze_albedo.png").c_str(), 0, bronzeAlbedo.GetAddressOf());
	DirectX::CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Textures/bronze_normals.png").c_str(), 0, bronzeNormal.GetAddressOf());
	DirectX::CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Textures/bronze_roughness.png").c_str(), 0, bronzeRoughness.GetAddressOf());
	DirectX::CreateWICTextureFromFile(Graphics::Device.Get(), Graphics::Context.Get(), FixPath(L"../../Assets/Textures/bronze_metal.png").c_str(), 0, bronzeMetal.GetAddressOf());

	// Creating materials
	std::shared_ptr<Material> woodMaterial = std::make_shared<Material>(DirectX::XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f), vertexShader, pixelShaderDefault);
	std::shared_ptr<Material> cobblestoneMaterial = std::make_shared<Material>(DirectX::XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f), vertexShader, pixelShaderDefault);
	std::shared_ptr<Material> bronzeMaterial = std::make_shared<Material>(DirectX::XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f), vertexShader, pixelShaderDefault);
	//std::shared_ptr<Material> material1 = std::make_shared<Material>(DirectX::XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f), vertexShader, pixelShaderDefault);
	//std::shared_ptr<Material> material2 = std::make_shared<Material>(DirectX::XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f), vertexShader, pixelShaderUV);
	//std::shared_ptr<Material> material3 = std::make_shared<Material>(DirectX::XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f), vertexShader, pixelShaderNormal);
	//std::shared_ptr<Material> material4 = std::make_shared<Material>(DirectX::XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f), vertexShader, pixelShaderCustom);
	//std::shared_ptr<Material> material5 = std::make_shared<Material>(DirectX::XMFLOAT4(0.5f, 1.0f, 0.5f, 1.0f), vertexShader, pixelShaderDefault);
	//std::shared_ptr<Material> material6 = std::make_shared<Material>(DirectX::XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f), vertexShader, pixelShaderCombo);
	//std::shared_ptr<Material> rockMaterial = std::make_shared<Material>(DirectX::XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f), vertexShader, pixelShaderDefault);

	// Adding textures and samplers
	woodMaterial->AddSampler(0, samplerState);
	woodMaterial->AddTextureSRV(0, woodAlbedo);
	woodMaterial->AddTextureSRV(1, woodNormal);
	woodMaterial->AddTextureSRV(2, woodRoughness);
	woodMaterial->AddTextureSRV(3, woodMetal);

	cobblestoneMaterial->AddSampler(0, samplerState);
	cobblestoneMaterial->AddTextureSRV(0, cobbleAlbedo);
	cobblestoneMaterial->AddTextureSRV(1, cobbleNormal);
	cobblestoneMaterial->AddTextureSRV(2, cobbleRoughness);
	cobblestoneMaterial->AddTextureSRV(3, cobbleMetal);

	bronzeMaterial->AddSampler(0, samplerState);
	bronzeMaterial->AddTextureSRV(0, bronzeAlbedo);
	bronzeMaterial->AddTextureSRV(1, bronzeNormal);
	bronzeMaterial->AddTextureSRV(2, bronzeRoughness);
	bronzeMaterial->AddTextureSRV(3, bronzeMetal);

	//material1->AddSampler(0,samplerState);
	//material1->AddTextureSRV(0,woodTexture);
	//material1->AddTextureSRV(1, genericNormal);
	//material2->AddSampler(0, samplerState);
	//material2->AddTextureSRV(0, woodTexture);
	//material3->AddSampler(0, samplerState);
	//material3->AddTextureSRV(0, steelTexture);
	//material4->AddSampler(0, samplerState);
	//material4->AddTextureSRV(0, steelTexture);
	//material5->AddSampler(0, samplerState);
	//material5->AddTextureSRV(0, steelTexture);
	//material5->AddTextureSRV(1, genericNormal);

	//rockMaterial->AddSampler(0, samplerState);
	//rockMaterial->AddTextureSRV(0, rockTexture);
	//rockMaterial->AddTextureSRV(1, rockNormal);

	// Adjusting scale and offset for testing
	//material5->SetScale(4.0f,4.0f);
	//material5->SetOffset(0.5f,0.5f);

	// Create meshes from obj files
	std::shared_ptr<Mesh> sphere = std::make_shared<Mesh>("sphere", FixPath("../../Assets/Meshes/sphere.obj").c_str());
	std::shared_ptr<Mesh> cube = std::make_shared<Mesh>("cube", FixPath("../../Assets/Meshes/cube.obj").c_str());
	std::shared_ptr<Mesh> cylinder = std::make_shared<Mesh>("cylinder", FixPath("../../Assets/Meshes/cylinder.obj").c_str());
	std::shared_ptr<Mesh> helix = std::make_shared<Mesh>("helix", FixPath("../../Assets/Meshes/helix.obj").c_str());
	std::shared_ptr<Mesh> quad = std::make_shared<Mesh>("quad", FixPath("../../Assets/Meshes/quad.obj").c_str());
	std::shared_ptr<Mesh> quad_double_sided = std::make_shared<Mesh>("double sided quad", FixPath("../../Assets/Meshes/quad_double_sided.obj").c_str());
	std::shared_ptr<Mesh> torus = std::make_shared<Mesh>("torus", FixPath("../../Assets/Meshes/torus.obj").c_str());

	// Adding meshes to mesh vector
	meshes.push_back(sphere);
	meshes.push_back(cube);
	meshes.push_back(cylinder);
	meshes.push_back(helix);
	meshes.push_back(quad);
	meshes.push_back(quad_double_sided);
	meshes.push_back(torus);

	//// adding game entities
	//gameEntities.push_back(std::make_shared<GameEntity>(sphere, material3));
	//gameEntities.push_back(std::make_shared<GameEntity>(cube, material3));
	//gameEntities.push_back(std::make_shared<GameEntity>(cylinder, material2));
	//gameEntities.push_back(std::make_shared<GameEntity>(helix, material2));
	//gameEntities.push_back(std::make_shared<GameEntity>(quad, material1));
	//gameEntities.push_back(std::make_shared<GameEntity>(quad_double_sided, material5));
	//gameEntities.push_back(std::make_shared<GameEntity>(torus, material4));
	//gameEntities.push_back(std::make_shared<GameEntity>(helix, material4));
	//gameEntities.push_back(std::make_shared<GameEntity>(cube, material6));
	//gameEntities.push_back(std::make_shared<GameEntity>(sphere, material1));
	// 
	// adding game entities
	gameEntities.push_back(std::make_shared<GameEntity>(sphere, cobblestoneMaterial));
	gameEntities.push_back(std::make_shared<GameEntity>(cube, cobblestoneMaterial));
	gameEntities.push_back(std::make_shared<GameEntity>(cylinder, cobblestoneMaterial));
	gameEntities.push_back(std::make_shared<GameEntity>(helix, woodMaterial));
	gameEntities.push_back(std::make_shared<GameEntity>(quad, woodMaterial));
	gameEntities.push_back(std::make_shared<GameEntity>(quad_double_sided, woodMaterial));
	gameEntities.push_back(std::make_shared<GameEntity>(torus, bronzeMaterial));
	gameEntities.push_back(std::make_shared<GameEntity>(helix, bronzeMaterial));
	gameEntities.push_back(std::make_shared<GameEntity>(cube, bronzeMaterial));
	//gameEntities.push_back(std::make_shared<GameEntity>(sphere, material1));

	// Spreading out game entities to see
	gameEntities[0]->GetTransform()->MoveAbsolute(-9, 0, 0);
	gameEntities[1]->GetTransform()->MoveAbsolute(-6, 0, 0);
	gameEntities[2]->GetTransform()->MoveAbsolute(-3, 0, 0);
	gameEntities[3]->GetTransform()->MoveAbsolute(0, 0, 0);
	gameEntities[5]->GetTransform()->MoveAbsolute(6, 0, 0);
	gameEntities[6]->GetTransform()->MoveAbsolute(9, 0, 0);
	gameEntities[7]->GetTransform()->MoveAbsolute(12, 0, 0);
	gameEntities[8]->GetTransform()->MoveAbsolute(15, 0, 0);
	//gameEntities[9]->GetTransform()->MoveAbsolute(18, 0, 0);

	// Making floor
	gameEntities[4]->GetTransform()->MoveAbsolute(0, -3, 0);
	gameEntities[4]->GetTransform()->SetScale(20,1,20);

	// SKYBOX STUFF
	// Loading skybox shaders
	Microsoft::WRL::ComPtr<ID3D11VertexShader> skyboxVertexShader = LoadVertexShader(L"SkyboxVS.cso");
	Microsoft::WRL::ComPtr<ID3D11PixelShader> skyboxPixelShader = LoadPixelShader(L"SkyboxPS.cso");

	// Creating skybox
	sky = make_shared<Sky>(
		samplerState, 
		skyboxPixelShader, 
		skyboxVertexShader, 
		cube,
		FixPath(L"../../Assets/Textures/Sky/right.png").c_str(),
		FixPath(L"../../Assets/Textures/Sky/left.png").c_str(),
		FixPath(L"../../Assets/Textures/Sky/up.png").c_str(),
		FixPath(L"../../Assets/Textures/Sky/down.png").c_str(),
		FixPath(L"../../Assets/Textures/Sky/front.png").c_str(),
		FixPath(L"../../Assets/Textures/Sky/back.png").c_str());
}	


// --------------------------------------------------------
// Handle resizing to match the new window size
//  - Eventually, we'll want to update our 3D camera
// --------------------------------------------------------
void Game::OnResize()
{
	CreatePostProcessResources();

	for (std::shared_ptr<Camera> camera : cameras) {
		if (camera) {
			camera->UpdateProjectionMatrix(Window::AspectRatio());
		}
	}
}

void Game::CreatePostProcessResources()
{
	ppSRV.Reset();
	ppRTV.Reset();
	ppSRV2.Reset();
	ppRTV2.Reset();

	// Post Process Render target creation
	D3D11_TEXTURE2D_DESC textureDesc = {};
	textureDesc.Width = Window::Width();
	textureDesc.Height = Window::Height();
	textureDesc.ArraySize = 1;
	textureDesc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
	textureDesc.CPUAccessFlags = 0;
	textureDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	textureDesc.MipLevels = 1;
	textureDesc.MiscFlags = 0;
	textureDesc.SampleDesc.Count = 1;
	textureDesc.SampleDesc.Quality = 0;
	textureDesc.Usage = D3D11_USAGE_DEFAULT;

	Microsoft::WRL::ComPtr<ID3D11Texture2D> ppTexture;
	Microsoft::WRL::ComPtr<ID3D11Texture2D> ppTexture2;
	Graphics::Device->CreateTexture2D(&textureDesc, 0, ppTexture.GetAddressOf());
	Graphics::Device->CreateTexture2D(&textureDesc, 0, ppTexture2.GetAddressOf());

	// Render target view
	D3D11_RENDER_TARGET_VIEW_DESC rtvDesc = {};
	rtvDesc.Format = textureDesc.Format;
	rtvDesc.Texture2D.MipSlice = 0;
	rtvDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;

	// First render target view
	Graphics::Device->CreateRenderTargetView(
		ppTexture.Get(),
		&rtvDesc,
		ppRTV.ReleaseAndGetAddressOf()
	);

	// Second render target view
	Graphics::Device->CreateRenderTargetView(
		ppTexture2.Get(),
		&rtvDesc,
		ppRTV2.ReleaseAndGetAddressOf()
	);

	// Creating shader resource view
	Graphics::Device->CreateShaderResourceView(
		ppTexture.Get(),
		0,
		ppSRV.ReleaseAndGetAddressOf()
	);

	Graphics::Device->CreateShaderResourceView(
		ppTexture2.Get(),
		0,
		ppSRV2.ReleaseAndGetAddressOf()
	);
}


Microsoft::WRL::ComPtr<ID3D11VertexShader> Game::LoadVertexShader(const std::wstring filePath)
{
	// Create vertex shader smart pointer being returned
	Microsoft::WRL::ComPtr<ID3D11VertexShader> vertexShader;

	// Load the vertex shader file and store it (using custom path)
	ID3DBlob* vertexShaderBlob;
	D3DReadFileToBlob(FixPath(filePath).c_str(), &vertexShaderBlob);
	Graphics::Device->CreateVertexShader(
		vertexShaderBlob->GetBufferPointer(),	// Get a pointer to the blob's contents
		vertexShaderBlob->GetBufferSize(),		// How big is that data?
		0,										// No classes in this shader
		vertexShader.GetAddressOf());			// The address of the ID3D11VertexShader pointer

	// Return new vertex shader
	return vertexShader;
}

Microsoft::WRL::ComPtr<ID3D11PixelShader> Game::LoadPixelShader(const std::wstring filePath)
{
	// Create pixel shader smart pointer being returned
	Microsoft::WRL::ComPtr<ID3D11PixelShader> pixelShader;

	// Load the pixel shader file and store it (using custom path)
	ID3DBlob* pixelShaderBlob;
	D3DReadFileToBlob(FixPath(filePath).c_str(), &pixelShaderBlob);
	Graphics::Device->CreatePixelShader(
		pixelShaderBlob->GetBufferPointer(),	// Pointer to blob's contents
		pixelShaderBlob->GetBufferSize(),		// How big is that data?
		0,										// No classes in this shader
		pixelShader.GetAddressOf());			// Address of the ID3D11PixelShader pointer

	// Return new pixel shader
	return pixelShader;
}


// --------------------------------------------------------
// Update your game here - user input, move objects, AI, etc.
// --------------------------------------------------------
void Game::Update(float deltaTime, float totalTime)
{
	Game::ImGuiUpdate(deltaTime);

	for (unsigned int i = 0; i < gameEntities.size(); i++) {
		if (i != 4) {
			gameEntities[i]->GetTransform()->SetRotation(0, totalTime, 0);
		}
	}

	cameras[activeCameraNum]->Update(deltaTime);

	// Example input checking: Quit if the escape key is pressed
	if (Input::KeyDown(VK_ESCAPE))
		Window::Quit();
}

void Game::ImGuiUpdate(float deltaTime)
{
	// Put this all in a helper method that is called from Game::Update()
	// Feed fresh data to ImGui
	ImGuiIO & io = ImGui::GetIO();
	io.DeltaTime = deltaTime;
	io.DisplaySize.x = (float)Window::Width();
	io.DisplaySize.y = (float)Window::Height();

	// Reset the frame
	ImGui_ImplDX11_NewFrame();
	ImGui_ImplWin32_NewFrame();
	ImGui::NewFrame();

	// Determine new input capture
	Input::SetKeyboardCapture(io.WantCaptureKeyboard);
	Input::SetMouseCapture(io.WantCaptureMouse);

	// Show the demo window
	//ImGui::ShowDemoWindow();

	// Create custom ImGui window
	ImGui::Begin("My Cool Window");

	// Assignment 2 UI components
	if(ImGui::CollapsingHeader("Window Info/Misc")) {
		// Framerate & Window res
		ImGui::Text("Framerate: %f fps", ImGui::GetIO().Framerate);
		ImGui::Text("Window Resolution: %dx%d", Window::Width(), Window::Height());

		// RGBA color picker
		//ImGui::ColorEdit4("RGBA color editor", &color.x);

		// Toggle demo window button
		if (ImGui::Button("Show Demo Window")) {
			showDemoWindow = !showDemoWindow;
		}

		// Custom widgets
		ImGui::Checkbox("My cool checkbox", &isChecked);
		ImGui::DragFloat("My cool dragfloat", &dragFloatValue);
		ImGui::InputFloat("My cool float input", &floatInputValue);

	}

	// Assignment 3 UI components
	if (ImGui::CollapsingHeader("Mesh Info")) {
		for (std::shared_ptr<Mesh> mesh : meshes) { 
			// Had some help from here converting strings to char*
			// https://stackoverflow.com/questions/7352099/stdstring-to-char
			ImGui::Text(mesh->GetMeshName().c_str());
			ImGui::BulletText("Vertices: %i", mesh->GetVertexCount());
			ImGui::BulletText("Indices: %i", mesh->GetIndexCount());
			ImGui::BulletText("Triangles: %i", mesh->GetIndexCount() / 3);
		}
	}

	//// Assignment 4 UI components
	//if (ImGui::CollapsingHeader("Mesh Values")) {
	//	//ImGui::DragFloat3("Offset", offset, 0.1f);
	//	ImGui::ColorEdit4("Color Tint", color);
	//}

	// I feel like there has to be a better way to do this, but I can't think of one atm
	// unsure if it warrant creating its own variables in header
	if (ImGui::CollapsingHeader("Game Entities")) {
		for (unsigned int i = 0; i < gameEntities.size(); i++) {
			ImGui::Text("Game Entity: %i", i);
			ImGui::PushID(i);

			// Get game entity transform
			std::shared_ptr<Transform> transform = gameEntities[i]->GetTransform();

			// Get game entity material
			std::shared_ptr<Material> material = gameEntities[i]->GetMaterial();
			
			// Convert and store temporarily as arrays
			float position[3] = { transform->GetPosition().x, transform->GetPosition().y, transform->GetPosition().z};
			float rotation[3] = { transform->GetPitchYawRoll().x, transform->GetPitchYawRoll().y, transform->GetPitchYawRoll().z };
			float scale[3] = { transform->GetScale().x, transform->GetScale().y, transform->GetScale().z};
			float colorTint[4] = { material->GetColorTint().x, material->GetColorTint().y, material->GetColorTint().z, material->GetColorTint().w };
			Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>* textures = material->GetSRVs();

			// Sliders
			ImGui::DragFloat3("Position", position, 0.1f);
			ImGui::DragFloat3("Rotation (Radians)", rotation, 0.1f);
			ImGui::DragFloat3("Scale", scale, 0.1f);

			// Texture info
			ImGui::Text("Texture Info");
			ImGui::ColorEdit4("Color Tint", colorTint);
			for (unsigned int j = 0; j < material->GetSRVsLength(); j++) {
				if (textures[j] != NULL) {
					ImGui::Image((void*)textures[j].Get(), ImVec2(100, 100));
				}
			}

			ImGui::Dummy(ImVec2(0.0f, 20.0f));

			// Update transform values
			transform->SetPosition(DirectX::XMFLOAT3(position));
			transform->SetRotation(DirectX::XMFLOAT3(rotation));
			transform->SetScale(DirectX::XMFLOAT3(scale));
			material->SetColorTint(DirectX::XMFLOAT4(colorTint));
			ImGui::PopID();
		}
	}

	if (ImGui::CollapsingHeader("Camera Stuff")) {
		// Active Camera Info
		ImGui::Text("Active Camera: %i", activeCameraNum);
		XMFLOAT3 cameraPos = cameras[activeCameraNum]->GetTransform()->GetPosition();
		ImGui::Text("Camera position: (x: %f, y: %f, z: %f)", cameraPos.x, cameraPos.y, cameraPos.z);
		ImGui::Text("Camera fov: %f", cameras[activeCameraNum]->GetFov());

		// Spacing
		ImGui::Dummy(ImVec2(0.0f, 20.0f));

		// Create list of selectable cameras
		for (int i = 0; i < cameras.size(); i++) {
			ImGui::PushID(i);

			ImGui::Text("Camera %i", i);
			ImGui::SameLine();
			if (ImGui::Button("Set active camera")) {
				activeCameraNum = i;
			}

			ImGui::PopID();
		}
	}
	
	// Assignment 9 UI Components
	if (ImGui::CollapsingHeader("Lighting Stuff")) {
		// Scene ambient color
		float tempAmbientColor[4] = { ambientColor.x, ambientColor.y, ambientColor.z, ambientColor.w };
		ImGui::ColorEdit4("Scene Ambient Color", tempAmbientColor);
		ambientColor = DirectX::XMFLOAT4(tempAmbientColor);

		// Spacing
		ImGui::Dummy(ImVec2(0.0f, 20.0f));

		// Light source color/intensities
		for (unsigned int i = 0; i < std::size(sceneLights); i++) {
			ImGui::PushID(i);
			float tempLightColor[3] = { sceneLights[i].Color.x, sceneLights[i].Color.y, sceneLights[i].Color.z };

			// Light info
			ImGui::Text("Light: %i", i);
			switch (sceneLights[i].Type) {
			case 0:
				ImGui::Text("Type: Directional");
				ImGui::Text("Light Direction: (x:%f, y:%f, z:%f)", sceneLights[i].Direction.x, sceneLights[i].Direction.y, sceneLights[i].Direction.z);
				break;
			case 1:
				ImGui::Text("Type: Point");
				ImGui::Text("Light Position: (x:%f, y:%f, z:%f)", sceneLights[i].Position.x, sceneLights[i].Position.y, sceneLights[i].Position.z);
				break;
			case 2:
				ImGui::Text("Type: Spot");
				ImGui::Text("Light Position: (x:%f, y:%f, z:%f)", sceneLights[i].Position.x, sceneLights[i].Position.y, sceneLights[i].Position.z);
				ImGui::Text("Light Direction: (x:%f, y:%f, z:%f)", sceneLights[i].Direction.x, sceneLights[i].Direction.y, sceneLights[i].Direction.z);
				break;
			}

			// Editable properties
			ImGui::ColorEdit3("Light ", tempLightColor);
			ImGui::DragFloat("Intensity", &sceneLights[i].Intensity, 0.1f);

			sceneLights[i].Color = DirectX::XMFLOAT3(tempLightColor);
			ImGui::PopID();
		}
	}

	// A12 Shadow mapping stuff
	if (ImGui::CollapsingHeader("ShadowMapSRV")) {
		ImGui::Image(shadowSRV.Get(), ImVec2(512, 512));
	}
	
	if (ImGui::CollapsingHeader("Post Processing")) {
		ImGui::DragInt("Blur Radius", &blurAmount, 1.0f, 0, 20);
	}

	ImGui::End();

	// Show demo window if toggled
	if (showDemoWindow == true) {
		ImGui::ShowDemoWindow();
	}
} 

// --------------------------------------------------------
// Clear the screen, redraw everything, present to the user
// --------------------------------------------------------
void Game::Draw(float deltaTime, float totalTime)
{
	// Frame START
	// - These things should happen ONCE PER FRAME
	// - At the beginning of Game::Draw() before drawing *anything*
	{
		// Clear the back buffer (erase what's on screen) and depth buffer
		const float color[4] = { 0.4f, 0.6f, 0.75f, 0.0f };
		Graphics::Context->ClearRenderTargetView(Graphics::BackBufferRTV.Get(),	color);
		Graphics::Context->ClearDepthStencilView(Graphics::DepthBufferDSV.Get(), D3D11_CLEAR_DEPTH, 1.0f, 0);

		// Clearing post processing render targets
		Graphics::Context->ClearRenderTargetView(ppRTV.Get(), color);
		Graphics::Context->ClearRenderTargetView(ppRTV2.Get(), color);
	}

	// Rendering shadow map
	// Resetting depth values to 1
	Graphics::Context->ClearDepthStencilView(shadowDSV.Get(), D3D11_CLEAR_DEPTH, 1.0f, 0);

	// Setting up output merger state
	ID3D11RenderTargetView* nullRTV{};
	Graphics::Context->OMSetRenderTargets(1, &nullRTV, shadowDSV.Get());

	// Deactivating pixel shader
	Graphics::Context->PSSetShader(0, 0, 0);

	// Setting rasterizer
	Graphics::Context->RSSetState(shadowRasterizer.Get());

	// Changing viewport
	D3D11_VIEWPORT viewport = {};
	viewport.Width = (float)shadowMapResolution;
	viewport.Height = (float)shadowMapResolution;
	viewport.MaxDepth = 1.0f;
	Graphics::Context->RSSetViewports(1, &viewport);

	// Rending entities for shadowmap
	Graphics::Context->VSSetShader(shadowVS.Get(), 0, 0);

	// cbuffer data
	struct ShadowVSData
	{
		DirectX::XMFLOAT4X4 world;
		DirectX::XMFLOAT4X4 view;
		DirectX::XMFLOAT4X4 proj;
	};

	ShadowVSData smvsData = {};
	smvsData.view = lightViewMatrix;
	smvsData.proj = lightProjectionMatrix;

	for (std::shared_ptr<GameEntity> gameEntity : gameEntities) {
		smvsData.world = gameEntity->GetTransform()->GetWorldMatrix();
		Graphics::FillAndBindNextConstantBuffer(
			&smvsData,
			sizeof(smvsData),
			D3D11_VERTEX_SHADER,
			0
		);

		gameEntity->Draw();
	}

	// Resetting pipeline
	viewport.Width = (float)Window::Width();
	viewport.Height = (float)Window::Height();
	Graphics::Context->RSSetViewports(1, &viewport);
	Graphics::Context->RSSetState(0);
	Graphics::Context->OMSetRenderTargets(
		1,
		Graphics::BackBufferRTV.GetAddressOf(),
		Graphics::DepthBufferDSV.Get()
	);

	// Setting render target for post processing
	Graphics::Context->OMSetRenderTargets(1, ppRTV2.GetAddressOf(), Graphics::DepthBufferDSV.Get());

	//for (std::shared_ptr<Mesh> mesh : meshes) {
	//	mesh->Draw();
	//}
	//triangle->Draw();
	for (std::shared_ptr<GameEntity> gameEntity : gameEntities) {
		gameEntity->GetMaterial()->BindTexturesAndSamplers();

		// Set the active vertex and pixel shaders
		//  - Once you start applying different shaders to different objects,
		//    these calls will need to happen multiple times per frame
		Graphics::Context->VSSetShader(gameEntity->GetMaterial()->GetVertexShader().Get(), 0, 0);
		Graphics::Context->PSSetShader(gameEntity->GetMaterial()->GetPixelShader().Get(), 0, 0);

		// Moved this to here, tried it outside but I think it got overwritten by the bind textures and samplers
		// probably not the most efficient
		Graphics::Context->PSSetShaderResources(5, 1, shadowSRV.GetAddressOf());
		Graphics::Context->PSSetSamplers(1, 1, shadowSampler.GetAddressOf());

		// Creating vertex shader data
		VertexShaderData vsData{};
		//vsData.colorTint = gameEntity->GetMaterial()->GetColorTint();
		vsData.worldMatrix = gameEntity->GetTransform()->GetWorldMatrix();

		// needs to be for active camera
		vsData.projMatrix = cameras[activeCameraNum]->GetProjMatrix();
		vsData.viewMatrix = cameras[activeCameraNum]->GetViewMatrix();
		vsData.worldInvTranspose = gameEntity->GetTransform()->GetWorldInverseTransposeMatrix();

		// shadowmap data
		vsData.lightView = lightViewMatrix;
		vsData.lightProjection = lightProjectionMatrix;

		// mapping/passing info to buffer
		Graphics::FillAndBindNextConstantBuffer(
			&vsData,
			sizeof(vsData),
			D3D11_VERTEX_SHADER,
			0);

		// Creating pixel shader data
		PixelShaderData psData{};
		// Just need to be careful of length matching cbuffer
		for (int i = 0; i < std::size(sceneLights); i++) {
			psData.lights[i] = sceneLights[i];
		}
		psData.colorTint = gameEntity->GetMaterial()->GetColorTint();
		psData.ambientColor = ambientColor;
		psData.totalTime = DirectX::XMFLOAT2(totalTime, 1);
		psData.scale = gameEntity->GetMaterial()->GetScale();
		psData.offset = gameEntity->GetMaterial()->GetOffset();
		psData.cameraPos = cameras[activeCameraNum]->GetTransform()->GetPosition();

		// mapping/passing info to buffer
		Graphics::FillAndBindNextConstantBuffer(
			&psData,
			sizeof(psData),
			D3D11_PIXEL_SHADER,
			0);

		gameEntity->Draw();
	}

	sky->Draw(cameras[activeCameraNum]);

	// Post processing
	// 
	//Graphics::Context->OMSetRenderTargets(1, &nullRTV, 0);
	Graphics::Context->OMSetRenderTargets(1, ppRTV.GetAddressOf(), 0);
	Graphics::Context->VSSetShader(ppVS.Get(), 0, 0);
	Graphics::Context->PSSetSamplers(0, 1, ppSampler.GetAddressOf());

	// Chromatic Aberration
	Graphics::Context->PSSetShaderResources(0, 1, ppSRV2.GetAddressOf());
	Graphics::Context->PSSetShader(chromaticAberration.Get(), 0, 0);
	Graphics::Context->Draw(3, 0);

	// Box Blur
	Graphics::Context->OMSetRenderTargets(1, Graphics::BackBufferRTV.GetAddressOf(), 0);
	Graphics::Context->PSSetShaderResources(0, 1, ppSRV.GetAddressOf());
	Graphics::Context->PSSetShader(ppPS.Get(), 0, 0);

	BoxBlurShaderData bbpsData = {};
	bbpsData.blurRadius = blurAmount;
	bbpsData.pixelWidth = 1.0f / Window::Width();
	bbpsData.pixelHeight = 1.0f / Window::Height();
	
	Graphics::FillAndBindNextConstantBuffer(
		&bbpsData,
		sizeof(bbpsData),
		D3D11_PIXEL_SHADER,
		0
	);

	Graphics::Context->Draw(3, 0);

	// DRAW ImGui UI
	{
		ImGui::Render(); // Turns this frame’s UI into renderable triangles
		ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData()); // Draws it to the scree
	}

	// Frame END
	// - These should happen exactly ONCE PER FRAME
	// - At the very end of the frame (after drawing *everything*)
	{
		ID3D11ShaderResourceView* nullSRVs[128] = {};
		Graphics::Context->PSSetShaderResources(0, 128, nullSRVs);

		// Present at the end of the frame
		bool vsync = Graphics::VsyncState();
		Graphics::SwapChain->Present(
			vsync ? 1 : 0,
			vsync ? 0 : DXGI_PRESENT_ALLOW_TEARING);

		// Re-bind back buffer and depth buffer after presenting
		Graphics::Context->OMSetRenderTargets(
			1,
			Graphics::BackBufferRTV.GetAddressOf(),
			Graphics::DepthBufferDSV.Get());
	}
}

//	Graphics::Context->OMSetRenderTargets(0, nullptr, nullptr);
// Graphics::Context->PSSetShaderResources(0, 1, nullSRVs);