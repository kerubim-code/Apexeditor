#include "respreview.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <objbase.h>
#include <wincodec.h>

#include <cstring>
#include <vector>

#include "appres.h"

#pragma comment(lib, "windowscodecs.lib")

namespace apex::respreview {

namespace {

ID3D11ShaderResourceView* g_srv = nullptr;

bool Upload(ID3D11Device* device, IWICImagingFactory* factory,
            IWICBitmapDecoder* decoder) {
    if (device == nullptr || factory == nullptr || decoder == nullptr)
        return false;

    IWICBitmapFrameDecode*  frame     = nullptr;
    IWICFormatConverter*    converter = nullptr;
    HRESULT hr = decoder->GetFrame(0, &frame);
    if (SUCCEEDED(hr))
        hr = factory->CreateFormatConverter(&converter);
    if (SUCCEEDED(hr))
        hr = converter->Initialize(frame, GUID_WICPixelFormat32bppRGBA,
                                   WICBitmapDitherTypeNone, nullptr, 0.0,
                                   WICBitmapPaletteTypeCustom);

    UINT width = 0, height = 0;
    if (SUCCEEDED(hr))
        hr = converter->GetSize(&width, &height);

    std::vector<unsigned char> pixels;
    if (SUCCEEDED(hr) && width > 0 && height > 0) {
        const size_t bytes = static_cast<size_t>(width) * height * 4u;
        pixels.resize(bytes);
        hr = converter->CopyPixels(nullptr, width * 4u,
                                   static_cast<UINT>(bytes), pixels.data());
    }

    if (converter != nullptr) converter->Release();
    if (frame != nullptr)     frame->Release();

    if (FAILED(hr) || pixels.empty())
        return false;

    D3D11_TEXTURE2D_DESC desc{};
    desc.Width              = width;
    desc.Height             = height;
    desc.MipLevels          = 1;
    desc.ArraySize          = 1;
    desc.Format             = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count   = 1;
    desc.Usage              = D3D11_USAGE_IMMUTABLE;
    desc.BindFlags          = D3D11_BIND_SHADER_RESOURCE;

    D3D11_SUBRESOURCE_DATA initial{};
    initial.pSysMem     = pixels.data();
    initial.SysMemPitch = width * 4u;

    ID3D11Texture2D* texture = nullptr;
    if (FAILED(device->CreateTexture2D(&desc, &initial, &texture)) ||
        texture == nullptr)
        return false;

    D3D11_SHADER_RESOURCE_VIEW_DESC view{};
    view.Format              = desc.Format;
    view.ViewDimension       = D3D11_SRV_DIMENSION_TEXTURE2D;
    view.Texture2D.MipLevels = 1;

    const HRESULT created = device->CreateShaderResourceView(texture, &view, &g_srv);
    texture->Release();

    if (FAILED(created)) {
        g_srv = nullptr;
        return false;
    }
    return true;
}

}  // namespace

bool Init(ID3D11Device* device) {
    Release();

    if (device == nullptr)
        return false;

    const HRSRC res = FindResourceW(nullptr, MAKEINTRESOURCEW(IDR_PREVIEW_MYRES),
                                    RT_RCDATA);
    if (res == nullptr)
        return false;

    const DWORD   bytes = SizeofResource(nullptr, res);
    const HGLOBAL block = LoadResource(nullptr, res);
    if (bytes == 0 || block == nullptr)
        return false;

    const void* raw = LockResource(block);
    if (raw == nullptr)
        return false;

    IWICImagingFactory* factory = nullptr;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr,
                                CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))) ||
        factory == nullptr)
        return false;

    bool    ok  = false;
    HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (mem != nullptr) {
        if (void* dst = GlobalLock(mem)) {
            std::memcpy(dst, raw, bytes);
            GlobalUnlock(mem);

            IStream* stream = nullptr;
            if (SUCCEEDED(CreateStreamOnHGlobal(mem, TRUE, &stream)) &&
                stream != nullptr) {
                IWICBitmapDecoder* decoder = nullptr;
                const HRESULT hr = factory->CreateDecoderFromStream(
                    stream, nullptr, WICDecodeMetadataCacheOnLoad, &decoder);
                if (SUCCEEDED(hr) && decoder != nullptr) {
                    ok = Upload(device, factory, decoder);
                    decoder->Release();
                }
                stream->Release();
            } else {
                GlobalFree(mem);
            }
        } else {
            GlobalFree(mem);
        }
    }

    factory->Release();
    return ok;
}

void Release() {
    if (g_srv != nullptr) {
        g_srv->Release();
        g_srv = nullptr;
    }
}

ImTextureID Texture() {
    return g_srv != nullptr ? reinterpret_cast<ImTextureID>(g_srv)
                            : ImTextureID_Invalid;
}

bool Ready() {
    return g_srv != nullptr;
}

}
