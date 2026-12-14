#include "renderer.h"

#include <d3dcompiler.h>
#include <cmath>
#include <wincodec.h>
#include <algorithm>
#include <cstring>

using Microsoft::WRL::ComPtr;

namespace {

constexpr float kDegToRad = 3.1415926535f / 180.0f;

// Must stay 16-byte aligned and match every wallpaper shader.hlsl
struct alignas(16) WallpaperParamsCB {
    float resolution[2];
    float time;
    float speed;
    float bgTop[4];        // rgb + intensity
    float bgBottom[4];     // rgb + particleDensity
    float wavePrimary[4];  // rgb + angleRadians
    float waveSecondary[4];// rgb + waveScale
    float particleColor[4]; // rgb + thickness
    float crop[2];
    int scene;
    float padding;
};

static_assert(sizeof(WallpaperParamsCB) % 16 == 0, "Constant buffer must be 16-byte aligned");

const char* kFullscreenVS = R"(
struct VSOut {
    float4 pos : SV_POSITION;
    float2 uv  : TEXCOORD0;
};

VSOut VSMain(uint id : SV_VertexID) {
    VSOut o;
    o.uv = float2((id << 1) & 2, id & 2);
    o.pos = float4(o.uv * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
    return o;
}
)";

std::wstring NarrowToWide(const char* str, size_t len) {
    if (!str || len == 0) return L"";
    int needed = MultiByteToWideChar(CP_UTF8, 0, str, static_cast<int>(len), nullptr, 0);
    if (needed <= 0) return L"";
    std::wstring out(needed, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, str, static_cast<int>(len), out.data(), needed);
    return out;
}

} // namespace

bool Renderer::Initialize(HWND hwnd, int width, int height, std::wstring& outError) {
    m_width = width > 0 ? width : 1;
    m_height = height > 0 ? height : 1;

    DXGI_SWAP_CHAIN_DESC scd = {};
    scd.BufferCount = 2;
    scd.BufferDesc.Width = static_cast<UINT>(m_width);
    scd.BufferDesc.Height = static_cast<UINT>(m_height);
    scd.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scd.OutputWindow = hwnd;
    scd.SampleDesc.Count = 1;
    scd.Windowed = TRUE;
    scd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;

    D3D_FEATURE_LEVEL featureLevels[] = {
        D3D_FEATURE_LEVEL_11_0,
        D3D_FEATURE_LEVEL_10_1,
        D3D_FEATURE_LEVEL_10_0
    };
    D3D_FEATURE_LEVEL createdLevel = D3D_FEATURE_LEVEL_11_0;

    HRESULT hr = D3D11CreateDeviceAndSwapChain(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
        D3D11_CREATE_DEVICE_BGRA_SUPPORT,
        featureLevels, ARRAYSIZE(featureLevels),
        D3D11_SDK_VERSION, &scd, &m_swapChain, &m_device, &createdLevel, &m_context
    );

    if (FAILED(hr)) {
        scd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
        scd.BufferCount = 1;
        hr = D3D11CreateDeviceAndSwapChain(
            nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
            D3D11_CREATE_DEVICE_BGRA_SUPPORT,
            featureLevels, ARRAYSIZE(featureLevels),
            D3D11_SDK_VERSION, &scd, &m_swapChain, &m_device, &createdLevel, &m_context
        );
    }

    if (FAILED(hr)) {
        outError = L"Failed to initialize Direct3D 11 device and swap chain.";
        return false;
    }

    ComPtr<IDXGIDevice> dxgiDevice;
    if (SUCCEEDED(m_device.As(&dxgiDevice))) {
        ComPtr<IDXGIAdapter> adapter;
        if (SUCCEEDED(dxgiDevice->GetAdapter(&adapter))) {
            ComPtr<IDXGIFactory> factory;
            if (SUCCEEDED(adapter->GetParent(IID_PPV_ARGS(&factory)))) {
                factory->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER);
            }
        }
    }

    if (!CreateRenderTarget()) {
        outError = L"Failed to create render target view.";
        return false;
    }

    ComPtr<ID3DBlob> vsBlob;
    ComPtr<ID3DBlob> errBlob;
    hr = D3DCompile(
        kFullscreenVS, std::strlen(kFullscreenVS), "FullscreenVS",
        nullptr, nullptr, "VSMain", "vs_5_0",
        D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &vsBlob, &errBlob
    );
    if (FAILED(hr)) {
        outError = L"Failed to compile built-in vertex shader.";
        return false;
    }

    hr = m_device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr, &m_vertexShader);
    if (FAILED(hr)) {
        outError = L"Failed to create vertex shader.";
        return false;
    }

    D3D11_BUFFER_DESC cbd = {};
    cbd.ByteWidth = sizeof(WallpaperParamsCB);
    cbd.Usage = D3D11_USAGE_DYNAMIC;
    cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cbd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

    hr = m_device->CreateBuffer(&cbd, nullptr, &m_constantBuffer);
    if (FAILED(hr)) {
        outError = L"Failed to create shader constant buffer.";
        return false;
    }

    return true;
}

void Renderer::Shutdown() {
    DetachPreview();
    if (m_context) {
        m_context->ClearState();
        m_context->Flush();
    }
    m_studioView.Reset();
    m_readback.Reset();
    m_studioTarget.Reset();
    m_image.Reset();
    m_sampler.Reset();
    m_scene = -1;
    m_constantBuffer.Reset();
    m_pixelShader.Reset();
    m_vertexShader.Reset();
    m_rtv.Reset();
    m_swapChain.Reset();
    m_context.Reset();
    m_device.Reset();
}

bool Renderer::CreateRenderTarget() {
    m_rtv.Reset();
    ComPtr<ID3D11Texture2D> backBuffer;
    if (FAILED(m_swapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer)))) return false;
    return SUCCEEDED(m_device->CreateRenderTargetView(backBuffer.Get(), nullptr, &m_rtv));
}

bool Renderer::Resize(int width, int height) {
    if (!m_swapChain || width <= 0 || height <= 0) return false;
    if (width == m_width && height == m_height) return true;

    m_width = width;
    m_height = height;
    m_context->OMSetRenderTargets(0, nullptr, nullptr);
    m_rtv.Reset();

    if (FAILED(m_swapChain->ResizeBuffers(0, static_cast<UINT>(m_width), static_cast<UINT>(m_height), DXGI_FORMAT_UNKNOWN, 0))) {
        return false;
    }
    return CreateRenderTarget();
}

bool Renderer::AttachPreview(HWND previewHwnd, int width, int height) {
    DetachPreview();
    if (!m_device || !previewHwnd || width <= 0 || height <= 0) return false;

    m_previewWidth = width;
    m_previewHeight = height;

    ComPtr<IDXGIDevice> dxgiDevice;
    ComPtr<IDXGIAdapter> adapter;
    ComPtr<IDXGIFactory> factory;
    if (FAILED(m_device.As(&dxgiDevice))) return false;
    if (FAILED(dxgiDevice->GetAdapter(&adapter))) return false;
    if (FAILED(adapter->GetParent(IID_PPV_ARGS(&factory)))) return false;

    DXGI_SWAP_CHAIN_DESC scd = {};
    scd.BufferCount = 2;
    scd.BufferDesc.Width = static_cast<UINT>(width);
    scd.BufferDesc.Height = static_cast<UINT>(height);
    scd.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scd.OutputWindow = previewHwnd;
    scd.SampleDesc.Count = 1;
    scd.Windowed = TRUE;
    scd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;

    HRESULT hr = factory->CreateSwapChain(m_device.Get(), &scd, &m_previewSwapChain);
    if (FAILED(hr)) {
        scd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
        scd.BufferCount = 1;
        hr = factory->CreateSwapChain(m_device.Get(), &scd, &m_previewSwapChain);
    }
    if (FAILED(hr)) return false;

    ComPtr<ID3D11Texture2D> backBuf;
    if (FAILED(m_previewSwapChain->GetBuffer(0, IID_PPV_ARGS(&backBuf)))) {
        DetachPreview();
        return false;
    }
    if (FAILED(m_device->CreateRenderTargetView(backBuf.Get(), nullptr, &m_previewRtv))) {
        DetachPreview();
        return false;
    }
    return true;
}

void Renderer::DetachPreview() {
    if (m_context) {
        m_context->OMSetRenderTargets(0, nullptr, nullptr);
    }
    m_previewRtv.Reset();
    m_previewSwapChain.Reset();
}

bool Renderer::SetScene(int scene) {
    if (scene < 0 && m_scene < 0) return true;
    if (scene < 0) {
        m_image.Reset();
        m_scene = -1;
        return true;
    }

    // Decode only the active JPEG. Commit the new view after the entire upload succeeds.
    const auto path = ScenePath(scene);
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICFormatConverter> converter;
    if (path.empty() || FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))) ||
        FAILED(factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ,
                                                  WICDecodeMetadataCacheOnDemand, &decoder)) ||
        FAILED(decoder->GetFrame(0, &frame)) || FAILED(factory->CreateFormatConverter(&converter))) return false;

    UINT width = 0, height = 0;
    if (FAILED(frame->GetSize(&width, &height)) || !width || !height) return false;
    ComPtr<IWICBitmapScaler> scaler;
    IWICBitmapSource* source = frame.Get();
    if (width > 1920) {
        height = MulDiv(height, 1920, width);
        width = 1920;
        if (FAILED(factory->CreateBitmapScaler(&scaler)) ||
            FAILED(scaler->Initialize(source, width, height, WICBitmapInterpolationModeFant))) return false;
        source = scaler.Get();
    }
    if (FAILED(converter->Initialize(source, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone,
                                     nullptr, 0, WICBitmapPaletteTypeCustom))) return false;
    std::vector<BYTE> pixels(width * height * 4);
    if (FAILED(converter->CopyPixels(nullptr, width * 4, static_cast<UINT>(pixels.size()), pixels.data()))) return false;

    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = width;
    desc.Height = height;
    desc.MipLevels = desc.ArraySize = desc.SampleDesc.Count = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.Usage = D3D11_USAGE_IMMUTABLE;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA data{pixels.data(), width * 4, 0};
    ComPtr<ID3D11Texture2D> texture;
    ComPtr<ID3D11ShaderResourceView> view;
    if (FAILED(m_device->CreateTexture2D(&desc, &data, &texture)) ||
        FAILED(m_device->CreateShaderResourceView(texture.Get(), nullptr, &view))) return false;
    if (!m_sampler) {
        D3D11_SAMPLER_DESC sampler{};
        sampler.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        sampler.AddressU = sampler.AddressV = sampler.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        sampler.ComparisonFunc = D3D11_COMPARISON_NEVER;
        if (FAILED(m_device->CreateSamplerState(&sampler, &m_sampler))) return false;
    }
    m_image = std::move(view);
    m_aspect = static_cast<float>(width) / static_cast<float>(height);
    m_scene = scene;
    return true;
}

bool Renderer::LoadPixelShader(const WallpaperPack& pack, int aeroScene, std::wstring& outError) {
    const auto& hlslPath = pack.shaderPath;
    if (!m_device) {
        outError = L"D3D11 device not initialized.";
        return false;
    }

    ComPtr<ID3DBlob> psBlob;
    ComPtr<ID3DBlob> errBlob;
    HRESULT hr = D3DCompileFromFile(
        hlslPath.c_str(), nullptr, D3D_COMPILE_STANDARD_FILE_INCLUDE,
        "PSMain", "ps_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &psBlob, &errBlob
    );

    if (FAILED(hr)) {
        if (errBlob && errBlob->GetBufferSize() > 0) {
            outError = NarrowToWide(static_cast<const char*>(errBlob->GetBufferPointer()), errBlob->GetBufferSize());
        } else {
            outError = L"Could not read or compile shader file: " + hlslPath;
        }
        return false;
    }

    ComPtr<ID3D11PixelShader> newShader;
    hr = m_device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), nullptr, &newShader);
    if (FAILED(hr)) {
        outError = L"Failed to create pixel shader object.";
        return false;
    }

    int scene = -1;
    if (pack.id == L"frutiger_aero") scene = AeroSceneId(aeroScene);
    if (pack.id == L"frutiger_metro") scene = 1;
    if (pack.id == L"windows_7") scene = 2;
    if (pack.id == L"windows_vista") scene = 3;
    if (!SetScene(scene)) {
        outError = L"Unable to load the wallpaper image.";
        return false;
    }
    m_pixelShader = std::move(newShader);
    return true;
}

void Renderer::DrawToTarget(ID3D11RenderTargetView* rtv, int width, int height, float elapsedTime, const WallpaperParams& params) {
    if (!m_device || !m_context || !rtv || !m_pixelShader) return;

    D3D11_MAPPED_SUBRESOURCE mapped = {};
    if (SUCCEEDED(m_context->Map(m_constantBuffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        auto* cb = reinterpret_cast<WallpaperParamsCB*>(mapped.pData);
        cb->resolution[0] = static_cast<float>(width);
        cb->resolution[1] = static_cast<float>(height);
        float ratio = static_cast<float>(width) / static_cast<float>(height) / m_aspect;
        cb->crop[0] = std::min(1.f, ratio);
        cb->crop[1] = std::min(1.f, 1.f / ratio);
        cb->scene = m_scene;
        cb->time = elapsedTime;
        cb->speed = params.speed;

        cb->bgTop[0] = params.bgTop.r;
        cb->bgTop[1] = params.bgTop.g;
        cb->bgTop[2] = params.bgTop.b;
        cb->bgTop[3] = params.intensity;

        cb->bgBottom[0] = params.bgBottom.r;
        cb->bgBottom[1] = params.bgBottom.g;
        cb->bgBottom[2] = params.bgBottom.b;
        cb->bgBottom[3] = params.particles;

        cb->wavePrimary[0] = params.wavePrimary.r;
        cb->wavePrimary[1] = params.wavePrimary.g;
        cb->wavePrimary[2] = params.wavePrimary.b;
        cb->wavePrimary[3] = params.angle * kDegToRad;

        cb->waveSecondary[0] = params.waveSecondary.r;
        cb->waveSecondary[1] = params.waveSecondary.g;
        cb->waveSecondary[2] = params.waveSecondary.b;
        cb->waveSecondary[3] = params.scale;

        cb->particleColor[0] = params.particleColor.r;
        cb->particleColor[1] = params.particleColor.g;
        cb->particleColor[2] = params.particleColor.b;
        cb->particleColor[3] = params.thickness;

        m_context->Unmap(m_constantBuffer.Get(), 0);
    }

    D3D11_VIEWPORT vp = {};
    vp.Width = static_cast<float>(width);
    vp.Height = static_cast<float>(height);
    vp.MinDepth = 0.0f;
    vp.MaxDepth = 1.0f;

    m_context->OMSetRenderTargets(1, &rtv, nullptr);
    m_context->RSSetViewports(1, &vp);

    m_context->IASetInputLayout(nullptr);
    m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    m_context->VSSetShader(m_vertexShader.Get(), nullptr, 0);
    m_context->PSSetShaderResources(0, 1, m_image.GetAddressOf());
    m_context->PSSetSamplers(0, 1, m_sampler.GetAddressOf());
    m_context->PSSetShader(m_pixelShader.Get(), nullptr, 0);

    ID3D11Buffer* cb = m_constantBuffer.Get();
    m_context->PSSetConstantBuffers(0, 1, &cb);
    m_context->Draw(3, 0);
}

void Renderer::Render(float elapsedTime, const WallpaperParams& params) {
    if (!m_swapChain || !m_rtv) return;
    DrawToTarget(m_rtv.Get(), m_width, m_height, elapsedTime, params);
    m_swapChain->Present(0, 0);
}

void Renderer::RenderPreview(float elapsedTime, const WallpaperParams& params) {
    if (!m_previewSwapChain || !m_previewRtv) return;
    DrawToTarget(m_previewRtv.Get(), m_previewWidth, m_previewHeight, elapsedTime, params);
    m_previewSwapChain->Present(0, 0);
}

bool Renderer::StudioFrame(float time, const WallpaperParams& params, std::string& pixels) {
    constexpr UINT width = 640, height = 360, stride = width * 4;
    if (!m_studioView) {
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = width;
        desc.Height = height;
        desc.MipLevels = desc.ArraySize = desc.SampleDesc.Count = 1;
        desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        desc.BindFlags = D3D11_BIND_RENDER_TARGET;
        if (FAILED(m_device->CreateTexture2D(&desc, nullptr, m_studioTarget.ReleaseAndGetAddressOf()))) return false;
        desc.Usage = D3D11_USAGE_STAGING;
        desc.BindFlags = 0;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        if (FAILED(m_device->CreateTexture2D(&desc, nullptr, &m_readback)) ||
            FAILED(m_device->CreateRenderTargetView(m_studioTarget.Get(), nullptr, &m_studioView))) return false;
    }
    DrawToTarget(m_studioView.Get(), width, height, time, params);
    m_context->CopyResource(m_readback.Get(), m_studioTarget.Get());
    D3D11_MAPPED_SUBRESOURCE mapped{};
    pixels.resize(stride * height);
    if (FAILED(m_context->Map(m_readback.Get(), 0, D3D11_MAP_READ, 0, &mapped))) return false;
    for (UINT row = 0; row < height; ++row) {
        memcpy(pixels.data() + row * stride, static_cast<BYTE*>(mapped.pData) + row * mapped.RowPitch, stride);
    }
    m_context->Unmap(m_readback.Get(), 0);
    return true;
}
