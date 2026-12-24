// renderer.h - Direct3D 11 renderer for Hawk Engine.
// D3D11 is used because Winlator translates it to Vulkan through DXVK.
#pragma once

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <d3d11.h>
#include <dxgi.h>
#include <wrl/client.h>

#include <cstdint>
#include <string>
#include <vector>

#include "geometry.h"
#include "hawk_math.h"
#include "scene.h"

namespace hawk {

using Microsoft::WRL::ComPtr;

class Renderer {
public:
    // Creates the device, swap chain, shaders, and meshes. On failure, see LastError().
    bool Init(HWND hwnd, int width, int height);

    // Call when the window's client area changes size.
    void Resize(int width, int height);

    // Clears the screen, draws every item, and presents the frame.
    void Render(const std::vector<DrawItem>& items, const Mat4& view, const Mat4& proj,
                const Vec3& cameraPos, float elapsedSeconds);

    void Shutdown();

    // Text describing the last failure. Empty if nothing has failed.
    const std::string& LastError() const { return error_; }

private:
    struct GpuMesh {
        ComPtr<ID3D11Buffer> vertexBuffer;
        ComPtr<ID3D11Buffer> indexBuffer;
        uint32_t indexCount = 0;
    };

    bool CreateTargets(int width, int height);
    bool CreatePipeline();
    bool CreateMeshes();
    bool Fail(const char* step, HRESULT hr);

    ComPtr<ID3D11Device> device_;
    ComPtr<ID3D11DeviceContext> context_;
    ComPtr<IDXGISwapChain> swapChain_;
    ComPtr<ID3D11RenderTargetView> rtv_;
    ComPtr<ID3D11DepthStencilView> dsv_;
    ComPtr<ID3D11VertexShader> vertexShader_;
    ComPtr<ID3D11PixelShader> pixelShader_;
    ComPtr<ID3D11InputLayout> inputLayout_;
    ComPtr<ID3D11Buffer> frameBuffer_;
    ComPtr<ID3D11Buffer> objectBuffer_;
    ComPtr<ID3D11RasterizerState> rasterizerState_;
    ComPtr<ID3D11DepthStencilState> depthState_;
    GpuMesh meshes_[3];  // indexed by static_cast<int>(MeshKind)
    int width_ = 0;
    int height_ = 0;
    std::string error_;
};

}  // namespace hawk
