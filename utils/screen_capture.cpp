#include "screen_capture.h"
#include <stdio.h>

// ── 辅助宏 ──────────────────────────────────────────────
#define SAFE_RELEASE(p)  \
    do {                 \
        if (p) {         \
            (p)->Release(); \
            (p) = nullptr; \
        }                \
    } while (0)

#define HR_CHECK(hr, msg)                                    \
    do {                                                     \
        if (FAILED(hr)) {                                    \
            fprintf(stderr, "[ScreenCapture] %s (0x%08lX)\n", \
                    msg, static_cast<unsigned long>(hr));    \
            Release();                                       \
            return false;                                    \
        }                                                    \
    } while (0)

// ── 构造 / 析构 ──────────────────────────────────────────
ScreenCapture::ScreenCapture() = default;

ScreenCapture::~ScreenCapture() {
    Release();
}

// ── 初始化 ──────────────────────────────────────────────
bool ScreenCapture::Init(int adapterIdx, int outputIdx) {
    // 1. 创建 DXGI Factory
    IDXGIFactory1* factory = nullptr;
    HRESULT hr = CreateDXGIFactory1(__uuidof(IDXGIFactory1), (void**)&factory);
    HR_CHECK(hr, "CreateDXGIFactory1 失败");

    // 2. 枚举适配器
    hr = factory->EnumAdapters(adapterIdx, &adapter_);
    SAFE_RELEASE(factory);
    HR_CHECK(hr, "EnumAdapters 失败");

    // 3. 枚举输出
    hr = adapter_->EnumOutputs(outputIdx, &output_);
    HR_CHECK(hr, "EnumOutputs 失败");

    // 4. 获取 IDXGIOutput1
    hr = output_->QueryInterface(__uuidof(IDXGIOutput1), (void**)&output1_);
    HR_CHECK(hr, "QueryInterface(IDXGIOutput1) 失败");

    // 5. 获取显示器尺寸
    DXGI_OUTPUT_DESC outputDesc;
    output_->GetDesc(&outputDesc);
    width_  = static_cast<int>(outputDesc.DesktopCoordinates.right -
                               outputDesc.DesktopCoordinates.left);
    height_ = static_cast<int>(outputDesc.DesktopCoordinates.bottom -
                               outputDesc.DesktopCoordinates.top);

    // 6. 创建 D3D11 设备
    D3D_FEATURE_LEVEL featureLevel;
    hr = D3D11CreateDevice(adapter_, D3D_DRIVER_TYPE_UNKNOWN, nullptr, 0,
                           nullptr, 0, D3D11_SDK_VERSION,
                           &device_, &featureLevel, &context_);
    HR_CHECK(hr, "D3D11CreateDevice 失败");

    // 7. 创建输出复制接口
    hr = output1_->DuplicateOutput(device_, &duplication_);
    HR_CHECK(hr, "DuplicateOutput 失败（请以管理员身份运行）");

    // 8. 创建暂存纹理（用于 GPU→CPU 读取）
    D3D11_TEXTURE2D_DESC texDesc = {};
    texDesc.Width          = static_cast<UINT>(width_);
    texDesc.Height         = static_cast<UINT>(height_);
    texDesc.MipLevels      = 1;
    texDesc.ArraySize      = 1;
    texDesc.Format         = DXGI_FORMAT_B8G8R8A8_UNORM;
    texDesc.SampleDesc.Count = 1;
    texDesc.Usage          = D3D11_USAGE_STAGING;
    texDesc.BindFlags      = 0;
    texDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    texDesc.MiscFlags      = 0;

    hr = device_->CreateTexture2D(&texDesc, nullptr, &staging_tex_);
    HR_CHECK(hr, "CreateTexture2D(暂存纹理) 失败");

    printf("[ScreenCapture] 初始化成功: %dx%d\n", width_, height_);
    return true;
}

// ── 获取帧 ──────────────────────────────────────────────
bool ScreenCapture::GetFrameRaw(uint8_t* data, int timeoutMs) {
    if (!duplication_ || !staging_tex_ || !data) {
        return false;
    }

    IDXGIResource* desktop_resource = nullptr;
    DXGI_OUTDUPL_FRAME_INFO frameInfo;

    HRESULT hr = duplication_->AcquireNextFrame(
        static_cast<UINT>(timeoutMs), &frameInfo, &desktop_resource);
    if (hr == DXGI_ERROR_WAIT_TIMEOUT) {
        return false;
    }
    if (FAILED(hr)) {
        return false;
    }

    ID3D11Texture2D* desktop_tex = nullptr;
    hr = desktop_resource->QueryInterface(__uuidof(ID3D11Texture2D),
                                          (void**)&desktop_tex);
    if (FAILED(hr)) {
        desktop_resource->Release();
        duplication_->ReleaseFrame();
        return false;
    }

    context_->CopyResource(staging_tex_, desktop_tex);

    desktop_tex->Release();
    desktop_resource->Release();
    duplication_->ReleaseFrame();

    D3D11_MAPPED_SUBRESOURCE mapped;
    hr = context_->Map(staging_tex_, 0, D3D11_MAP_READ, 0, &mapped);
    if (FAILED(hr)) {
        return false;
    }
    //add check rowPitch
    // 逐行拷贝（考虑 RowPitch 可能 != width*4）
    const uint8_t* src = static_cast<const uint8_t*>(mapped.pData);
    const int rowSize = width_ * 4;
    for (int y = 0; y < height_; ++y) {
        memcpy(data + y * rowSize, src + y * mapped.RowPitch, rowSize);
    }

    context_->Unmap(staging_tex_, 0);
    return true;
}

// ── 释放资源 ────────────────────────────────────────────
void ScreenCapture::Release() {
    SAFE_RELEASE(duplication_);
    SAFE_RELEASE(staging_tex_);
    SAFE_RELEASE(output1_);
    SAFE_RELEASE(output_);
    SAFE_RELEASE(adapter_);
    SAFE_RELEASE(context_);
    SAFE_RELEASE(device_);
    width_ = height_ = 0;
}
