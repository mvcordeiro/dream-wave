#pragma once

#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <wrl/client.h>
#include <string>

#include "wallpaper.h"

class Renderer {
public:
    bool Initialize(HWND hwnd, int width, int height, std::wstring& outError);
    void Shutdown();

    bool Resize(int width, int height);
    bool LoadPixelShader(const WallpaperPack& pack, int aeroScene, std::wstring& outError);
    bool SetScene(int scene);
    bool StudioFrame(float time, const WallpaperParams& params, std::string& pixels);
    void Render(float elapsedTime, const WallpaperParams& params);

    // Optional live embedded preview inside the Options UI (shares D3D11 device & shader!)
    bool AttachPreview(HWND previewHwnd, int width, int height);
    void DetachPreview();
    void RenderPreview(float elapsedTime, const WallpaperParams& params);

    bool IsReady() const { return m_device != nullptr && m_pixelShader != nullptr; }

private:
    bool CreateRenderTarget();
    void DrawToTarget(ID3D11RenderTargetView* rtv, int width, int height, float elapsedTime, const WallpaperParams& params);

    Microsoft::WRL::ComPtr<ID3D11Device> m_device;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> m_context;
    Microsoft::WRL::ComPtr<IDXGISwapChain> m_swapChain;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_rtv;

    Microsoft::WRL::ComPtr<IDXGISwapChain> m_previewSwapChain;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_previewRtv;
    int m_previewWidth = 1;
    int m_previewHeight = 1;

    Microsoft::WRL::ComPtr<ID3D11VertexShader> m_vertexShader;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> m_pixelShader;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_constantBuffer;

    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_image;
    Microsoft::WRL::ComPtr<ID3D11SamplerState> m_sampler;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> m_studioTarget, m_readback;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_studioView;
    float m_aspect = 1.f;
    int m_scene = -1;

    int m_width = 1;
    int m_height = 1;
};
