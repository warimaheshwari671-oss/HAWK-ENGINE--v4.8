// renderer.cpp - Direct3D 11 device, swap chain, shaders, and the draw loop.
#include "renderer.h"

#include <d3dcompiler.h>

#include <cstdio>

namespace hawk {
namespace {

// These structs must match the cbuffers in kShaderSource, field for field.
struct FrameConstants {
    Mat4 view;
    Mat4 proj;
    Vec3 cameraPos;
    float time;
    Vec3 lightDir;
    float pad0;
    Vec3 lightColor;
    float pad1;
};

struct ObjectConstants {
    Mat4 world;
    float tint[4];
};

static_assert(sizeof(FrameConstants) == 176, "FrameConstants must match the HLSL FrameCB layout");
static_assert(sizeof(ObjectConstants) == 80, "ObjectConstants must match the HLSL ObjectCB layout");

const char kShaderSource[] = R"HLSL(
cbuffer FrameCB : register(b0)
{
    row_major float4x4 View;
    row_major float4x4 Proj;
    float3 CameraPos;
    float  Time;
    float3 LightDir;
    float  Pad0;
    float3 LightColor;
    float  Pad1;
};

cbuffer ObjectCB : register(b1)
{
    row_major float4x4 World;
    float4 Tint;
};

struct VSInput
{
    float3 Position : POSITION;
    float3 Normal   : NORMAL;
};

struct VSOutput
{
    float4 Position : SV_POSITION;
    float3 WorldPos : TEXCOORD0;
    float3 WorldNrm : TEXCOORD1;
};

VSOutput VSMain(VSInput vin)
{
    VSOutput o;
    float4 wp = mul(float4(vin.Position, 1.0f), World);
    o.WorldPos = wp.xyz;
    o.WorldNrm = mul(float4(vin.Normal, 0.0f), World).xyz;
    o.Position = mul(mul(wp, View), Proj);
    return o;
}

float4 PSMain(VSOutput pin) : SV_TARGET
{
    float3 n = normalize(pin.WorldNrm);
    float3 l = normalize(-LightDir);
    float3 v = normalize(CameraPos - pin.WorldPos);
    float3 h = normalize(l + v);

    float diffuse  = saturate(dot(n, l));
    float specular = pow(saturate(dot(n, h)), 64.0f) * 0.8f;
    float fresnel  = pow(1.0f - saturate(dot(n, v)), 3.0f);
    float pulse    = 0.8f + 0.2f * sin(Time * 2.0f);

    float3 ambient  = float3(0.08f, 0.10f, 0.14f);
    float3 hawkGlow = float3(0.45f, 0.70f, 1.00f);

    float3 color = Tint.rgb * (ambient + LightColor * diffuse)
                 + LightColor * specular
                 + hawkGlow * fresnel * pulse * 0.35f;

    color = color / (color + 1.0f);              // soft tone mapping
    color = pow(saturate(color), 1.0f / 2.2f);   // gamma for an 8-bit back buffer
    return float4(color, 1.0f);
}
)HLSL";

// Compiles one shader entry point. On failure, `error` receives the compiler's messages.
bool CompileStage(const char* entry, const char* target, ID3DBlob** blob, std::string& error) {
    Microsoft::WRL::ComPtr<ID3DBlob> messages;
    const HRESULT hr = D3DCompile(kShaderSource, sizeof(kShaderSource) - 1, "hawk_builtin.hlsl",
                                  nullptr, nullptr, entry, target, D3DCOMPILE_ENABLE_STRICTNESS, 0,
                                  blob, messages.GetAddressOf());
    if (FAILED(hr)) {
        error = std::string("Shader ") + entry + " did not compile";
        if (messages.Get() != nullptr) {
            error += ": ";
            error.append(static_cast<const char*>(messages->GetBufferPointer()), messages->GetBufferSize());
        }
        return false;
    }
    return true;
}

std::string HexString(HRESULT hr) {
    char text[16];
    std::snprintf(text, sizeof(text), "0x%08X", static_cast<unsigned int>(hr));
    return text;
}

}  // namespace

bool Renderer::Fail(const char* step, HRESULT hr) {
    error_ = std::string(step) + " failed, HRESULT " + HexString(hr);
    return false;
}

bool Renderer::Init(HWND hwnd, int width, int height) {
    width_ = width;
    height_ = height;

    DXGI_SWAP_CHAIN_DESC desc{};
    desc.BufferCount = 2;
    desc.BufferDesc.Width = static_cast<UINT>(width);
    desc.BufferDesc.Height = static_cast<UINT>(height);
    desc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.BufferDesc.RefreshRate.Numerator = 60;
    desc.BufferDesc.RefreshRate.Denominator = 1;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.OutputWindow = hwnd;
    desc.SampleDesc.Count = 1;
    desc.Windowed = TRUE;
    desc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_0};
    const HRESULT hr = D3D11CreateDeviceAndSwapChain(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, levels, 1, D3D11_SDK_VERSION, &desc,
        swapChain_.GetAddressOf(), device_.GetAddressOf(), nullptr, context_.GetAddressOf());
    if (FAILED(hr)) return Fail("Creating the Direct3D 11 device", hr);

    if (!CreateTargets(width, height)) return false;
    if (!CreatePipeline()) return false;
    return CreateMeshes();
}

bool Renderer::CreateTargets(int width, int height) {
    rtv_.Reset();
    dsv_.Reset();

    ComPtr<ID3D11Texture2D> backBuffer;
    HRESULT hr = swapChain_->GetBuffer(0, IID_PPV_ARGS(backBuffer.GetAddressOf()));
    if (FAILED(hr)) return Fail("Getting the back buffer", hr);

    hr = device_->CreateRenderTargetView(backBuffer.Get(), nullptr, rtv_.GetAddressOf());
    if (FAILED(hr)) return Fail("Creating the render target view", hr);

    D3D11_TEXTURE2D_DESC depthDesc{};
    depthDesc.Width = static_cast<UINT>(width);
    depthDesc.Height = static_cast<UINT>(height);
    depthDesc.MipLevels = 1;
    depthDesc.ArraySize = 1;
    depthDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
    depthDesc.SampleDesc.Count = 1;
    depthDesc.Usage = D3D11_USAGE_DEFAULT;
    depthDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;

    ComPtr<ID3D11Texture2D> depthBuffer;
    hr = device_->CreateTexture2D(&depthDesc, nullptr, depthBuffer.GetAddressOf());
    if (FAILED(hr)) return Fail("Creating the depth buffer", hr);

    hr = device_->CreateDepthStencilView(depthBuffer.Get(), nullptr, dsv_.GetAddressOf());
    if (FAILED(hr)) return Fail("Creating the depth view", hr);

    return true;
}

bool Renderer::CreatePipeline() {
    ComPtr<ID3DBlob> vsBlob;
    ComPtr<ID3DBlob> psBlob;
    if (!CompileStage("VSMain", "vs_5_0", vsBlob.GetAddressOf(), error_)) return false;
    if (!CompileStage("PSMain", "ps_5_0", psBlob.GetAddressOf(), error_)) return false;

    HRESULT hr = device_->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(),
                                             nullptr, vertexShader_.GetAddressOf());
    if (FAILED(hr)) return Fail("Creating the vertex shader", hr);

    hr = device_->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), nullptr,
                                    pixelShader_.GetAddressOf());
    if (FAILED(hr)) return Fail("Creating the pixel shader", hr);

    const D3D11_INPUT_ELEMENT_DESC layout[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
    };
    hr = device_->CreateInputLayout(layout, 2, vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(),
                                    inputLayout_.GetAddressOf());
    if (FAILED(hr)) return Fail("Creating the input layout", hr);

    D3D11_BUFFER_DESC cbDesc{};
    cbDesc.Usage = D3D11_USAGE_DEFAULT;
    cbDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cbDesc.ByteWidth = static_cast<UINT>(sizeof(FrameConstants));
    hr = device_->CreateBuffer(&cbDesc, nullptr, frameBuffer_.GetAddressOf());
    if (FAILED(hr)) return Fail("Creating the frame constant buffer", hr);

    cbDesc.ByteWidth = static_cast<UINT>(sizeof(ObjectConstants));
    hr = device_->CreateBuffer(&cbDesc, nullptr, objectBuffer_.GetAddressOf());
    if (FAILED(hr)) return Fail("Creating the object constant buffer", hr);

    D3D11_RASTERIZER_DESC raster{};
    raster.FillMode = D3D11_FILL_SOLID;
    raster.CullMode = D3D11_CULL_NONE;  // no back-face culling yet, so triangle winding doesn't matter
    raster.DepthClipEnable = TRUE;
    hr = device_->CreateRasterizerState(&raster, rasterizerState_.GetAddressOf());
    if (FAILED(hr)) return Fail("Creating the rasterizer state", hr);

    D3D11_DEPTH_STENCIL_DESC depthDesc{};
    depthDesc.DepthEnable = TRUE;
    depthDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
    depthDesc.DepthFunc = D3D11_COMPARISON_LESS;
    hr = device_->CreateDepthStencilState(&depthDesc, depthState_.GetAddressOf());
    if (FAILED(hr)) return Fail("Creating the depth state", hr);

    return true;
}

bool Renderer::CreateMeshes() {
    for (int k = 0; k < 3; ++k) {
        const MeshData data = MakeMesh(static_cast<MeshKind>(k));
        GpuMesh& gpu = meshes_[k];

        D3D11_BUFFER_DESC vbDesc{};
        vbDesc.Usage = D3D11_USAGE_IMMUTABLE;
        vbDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        vbDesc.ByteWidth = static_cast<UINT>(data.vertices.size() * sizeof(Vertex));
        D3D11_SUBRESOURCE_DATA vbData{};
        vbData.pSysMem = data.vertices.data();
        HRESULT hr = device_->CreateBuffer(&vbDesc, &vbData, gpu.vertexBuffer.GetAddressOf());
        if (FAILED(hr)) return Fail("Creating a vertex buffer", hr);

        D3D11_BUFFER_DESC ibDesc{};
        ibDesc.Usage = D3D11_USAGE_IMMUTABLE;
        ibDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;
        ibDesc.ByteWidth = static_cast<UINT>(data.indices.size() * sizeof(uint32_t));
        D3D11_SUBRESOURCE_DATA ibData{};
        ibData.pSysMem = data.indices.data();
        hr = device_->CreateBuffer(&ibDesc, &ibData, gpu.indexBuffer.GetAddressOf());
        if (FAILED(hr)) return Fail("Creating an index buffer", hr);

        gpu.indexCount = static_cast<uint32_t>(data.indices.size());
    }
    return true;
}

void Renderer::Resize(int width, int height) {
    if (swapChain_.Get() == nullptr || width <= 0 || height <= 0) return;
    if (width == width_ && height == height_) return;

    context_->OMSetRenderTargets(0, nullptr, nullptr);
    rtv_.Reset();
    dsv_.Reset();

    const HRESULT hr = swapChain_->ResizeBuffers(0, static_cast<UINT>(width), static_cast<UINT>(height),
                                                 DXGI_FORMAT_UNKNOWN, 0);
    if (FAILED(hr)) {
        Fail("Resizing the swap chain", hr);
        return;
    }
    width_ = width;
    height_ = height;
    CreateTargets(width, height);
}

void Renderer::Render(const std::vector<DrawItem>& items, const Mat4& view, const Mat4& proj,
                      const Vec3& cameraPos, float elapsedSeconds) {
    if (rtv_.Get() == nullptr || dsv_.Get() == nullptr) return;

    ID3D11RenderTargetView* targets[] = {rtv_.Get()};
    context_->OMSetRenderTargets(1, targets, dsv_.Get());

    const float clearColor[4] = {0.02f, 0.025f, 0.04f, 1.0f};
    context_->ClearRenderTargetView(rtv_.Get(), clearColor);
    context_->ClearDepthStencilView(dsv_.Get(), D3D11_CLEAR_DEPTH, 1.0f, 0);

    D3D11_VIEWPORT viewport{};
    viewport.Width = static_cast<float>(width_);
    viewport.Height = static_cast<float>(height_);
    viewport.MaxDepth = 1.0f;
    context_->RSSetViewports(1, &viewport);
    context_->RSSetState(rasterizerState_.Get());
    context_->OMSetDepthStencilState(depthState_.Get(), 0);

    context_->IASetInputLayout(inputLayout_.Get());
    context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context_->VSSetShader(vertexShader_.Get(), nullptr, 0);
    context_->PSSetShader(pixelShader_.Get(), nullptr, 0);

    FrameConstants frame{};
    frame.view = view;
    frame.proj = proj;
    frame.cameraPos = cameraPos;
    frame.time = elapsedSeconds;
    frame.lightDir = Normalize(Vec3{-0.4f, -1.0f, 0.6f});
    frame.lightColor = Vec3{1.0f, 0.97f, 0.92f};
    context_->UpdateSubresource(frameBuffer_.Get(), 0, nullptr, &frame, 0, 0);

    ID3D11Buffer* frameCb = frameBuffer_.Get();
    ID3D11Buffer* objectCb = objectBuffer_.Get();
    context_->VSSetConstantBuffers(0, 1, &frameCb);
    context_->VSSetConstantBuffers(1, 1, &objectCb);
    context_->PSSetConstantBuffers(0, 1, &frameCb);
    context_->PSSetConstantBuffers(1, 1, &objectCb);

    for (const DrawItem& item : items) {
        ObjectConstants object{};
        object.world = item.world;
        object.tint[0] = item.color.x;
        object.tint[1] = item.color.y;
        object.tint[2] = item.color.z;
        object.tint[3] = 1.0f;
        context_->UpdateSubresource(objectBuffer_.Get(), 0, nullptr, &object, 0, 0);

        const GpuMesh& gpu = meshes_[static_cast<int>(item.mesh)];
        ID3D11Buffer* vertexBuffer = gpu.vertexBuffer.Get();
        const UINT stride = static_cast<UINT>(sizeof(Vertex));
        const UINT offset = 0;
        context_->IASetVertexBuffers(0, 1, &vertexBuffer, &stride, &offset);
        context_->IASetIndexBuffer(gpu.indexBuffer.Get(), DXGI_FORMAT_R32_UINT, 0);
        context_->DrawIndexed(gpu.indexCount, 0, 0);
    }

    swapChain_->Present(1, 0);
}

void Renderer::Shutdown() {
    if (context_.Get() != nullptr) {
        context_->ClearState();
        context_->Flush();
    }
    for (GpuMesh& mesh : meshes_) {
        mesh.vertexBuffer.Reset();
        mesh.indexBuffer.Reset();
    }
    rasterizerState_.Reset();
    depthState_.Reset();
    frameBuffer_.Reset();
    objectBuffer_.Reset();
    inputLayout_.Reset();
    vertexShader_.Reset();
    pixelShader_.Reset();
    rtv_.Reset();
    dsv_.Reset();
    swapChain_.Reset();
    context_.Reset();
    device_.Reset();
}

}  // namespace hawk
