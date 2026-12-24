// main.cpp - window, input, and the frame loop for Hawk Engine 4.8.
#include "renderer.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <memory>
#include <vector>

#include "hawk_math.h"
#include "scene.h"

namespace {

constexpr wchar_t kWindowClass[] = L"HawkEngineWindow";
constexpr wchar_t kWindowTitle[] = L"Hawk Engine 4.8";
constexpr int kStartWidth = 1280;
constexpr int kStartHeight = 720;

hawk::Renderer* g_renderer = nullptr;

LRESULT CALLBACK WndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
        case WM_SIZE:
            if (g_renderer != nullptr && wParam != SIZE_MINIMIZED) {
                g_renderer->Resize(static_cast<int>(LOWORD(lParam)), static_cast<int>(HIWORD(lParam)));
            }
            return 0;
        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcW(hwnd, message, wParam, lParam);
    }
}

bool KeyDown(int virtualKey) { return (GetAsyncKeyState(virtualKey) & 0x8000) != 0; }

// Arrow keys turn the camera. W/S/A/D move, E or Space rise, and Q descends.
void UpdateCamera(hawk::Camera& camera, float dt) {
    const float turnSpeed = 1.6f;  // radians per second
    const float moveSpeed = 7.0f;  // units per second

    if (KeyDown(VK_LEFT)) camera.yaw -= turnSpeed * dt;
    if (KeyDown(VK_RIGHT)) camera.yaw += turnSpeed * dt;
    if (KeyDown(VK_UP)) camera.pitch += turnSpeed * dt;
    if (KeyDown(VK_DOWN)) camera.pitch -= turnSpeed * dt;
    camera.pitch = std::clamp(camera.pitch, -1.5f, 1.5f);

    const hawk::Vec3 forward = camera.Forward();
    const hawk::Vec3 right = camera.Right();
    const hawk::Vec3 up{0.0f, 1.0f, 0.0f};

    hawk::Vec3 move{};
    if (KeyDown('W')) move = move + forward;
    if (KeyDown('S')) move = move - forward;
    if (KeyDown('D')) move = move + right;
    if (KeyDown('A')) move = move - right;
    if (KeyDown('E') || KeyDown(VK_SPACE)) move = move + up;
    if (KeyDown('Q')) move = move - up;

    camera.position = camera.position + hawk::Normalize(move) * (moveSpeed * dt);
}

}  // namespace

int WINAPI WinMain(HINSTANCE instance, HINSTANCE /*previousInstance*/, LPSTR /*commandLine*/,
                   int showCommand) {
    WNDCLASSEXW wc{};
    wc.cbSize = static_cast<UINT>(sizeof(wc));
    wc.lpfnWndProc = WndProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kWindowClass;
    if (!RegisterClassExW(&wc)) return 1;

    // Size the window so its client area is exactly the requested resolution.
    RECT rect{0, 0, kStartWidth, kStartHeight};
    AdjustWindowRect(&rect, WS_OVERLAPPEDWINDOW, FALSE);
    HWND hwnd = CreateWindowExW(0, kWindowClass, kWindowTitle, WS_OVERLAPPEDWINDOW, CW_USEDEFAULT,
                                CW_USEDEFAULT, rect.right - rect.left, rect.bottom - rect.top,
                                nullptr, nullptr, instance, nullptr);
    if (hwnd == nullptr) return 1;
    ShowWindow(hwnd, showCommand);
    UpdateWindow(hwnd);

    hawk::Renderer renderer;
    if (!renderer.Init(hwnd, kStartWidth, kStartHeight)) {
        const std::string text = renderer.LastError();
        MessageBoxA(hwnd, text.c_str(), "Hawk Engine could not start Direct3D", MB_ICONERROR);
        DestroyWindow(hwnd);
        return 1;
    }
    g_renderer = &renderer;

    hawk::Camera camera;
    hawk::Node* spinner = nullptr;
    const std::unique_ptr<hawk::Node> scene = hawk::BuildDemoScene(spinner);

    const auto start = std::chrono::steady_clock::now();
    auto last = start;
    bool running = true;
    while (running) {
        MSG msg{};
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) running = false;
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (!running || KeyDown(VK_ESCAPE)) break;

        const auto now = std::chrono::steady_clock::now();
        const float dt = std::chrono::duration<float>(now - last).count();
        const float elapsed = std::chrono::duration<float>(now - start).count();
        last = now;

        UpdateCamera(camera, dt);
        if (spinner != nullptr) {
            spinner->rotation.y = elapsed * 0.6f;
            spinner->rotation.x = 0.15f * std::sin(elapsed * 0.7f);
        }

        RECT client{};
        GetClientRect(hwnd, &client);
        const float clientWidth = static_cast<float>(std::max<LONG>(client.right - client.left, 1));
        const float clientHeight = static_cast<float>(std::max<LONG>(client.bottom - client.top, 1));

        std::vector<hawk::DrawItem> items;
        scene->Collect(hawk::Identity(), items);
        renderer.Render(items, camera.View(),
                        hawk::PerspectiveFovLH(hawk::kPi / 3.0f, clientWidth / clientHeight, 0.1f, 200.0f),
                        camera.position, elapsed);
    }

    g_renderer = nullptr;
    renderer.Shutdown();
    if (IsWindow(hwnd)) DestroyWindow(hwnd);
    return 0;
}
