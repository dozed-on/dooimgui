#pragma once
#include <windows.h>
#include <dxgi.h>
#include <dxgi1_2.h>
#include <d3d11.h>
#include <cstdint>

#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3d11.lib")

class ScreenCapture {
public:
    ScreenCapture();
    ~ScreenCapture();

    // 初始化（枚举适配器、输出、创建设备、输出复制接口）
    // 返回 true 表示成功
    bool Init(int adapterIdx = 0, int outputIdx = 0);

    // 获取最新一帧原始 BGRA 数据
    // 调用前需确保 data 有足够的空间：Width() * Height() * 4 字节
    // 返回 true 表示成功获取到帧
    // timeoutMs: AcquireNextFrame 超时时间（毫秒）
    bool GetFrameRaw(uint8_t* data, int timeoutMs = 16);

    // 获取屏幕宽高
    int Width() const { return width_; }
    int Height() const { return height_; }

    // 是否已初始化
    bool IsValid() const { return duplication_ != nullptr; }

private:
    // 释放所有 COM 资源
    void Release();

    int width_ = 0;
    int height_ = 0;

    ID3D11Device* device_ = nullptr;
    ID3D11DeviceContext* context_ = nullptr;
    IDXGIAdapter* adapter_ = nullptr;
    IDXGIOutput* output_ = nullptr;
    IDXGIOutput1* output1_ = nullptr;
    IDXGIOutputDuplication* duplication_ = nullptr;
    ID3D11Texture2D* staging_tex_ = nullptr;
};
