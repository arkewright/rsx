#include <pch.h>
#include <core/render/dx.h>
#include <core/input/input.h>
#include <core/window.h>
#include <core/render/preview/preview.h>

#include <DirectXTex.h>
#include <DirectXTexPNG.h>

#if !defined(BUILD_NOGUI)
#include <SDL3/SDL.h>
#endif

#define ToScratchImage reinterpret_cast<DirectX::ScratchImage*>(m_texture)

extern CDXParentHandler* g_dxHandler;
extern PreviewSettings_t g_PreviewSettings;

CTexture::CTexture(const char* const buf, const size_t bufSize, const size_t width, const size_t height, const DXGI_FORMAT imgFormat, const size_t arraySize, const size_t mipLevels)
    : m_width(width), m_height(height), m_texture(nullptr), m_shaderResourceView(nullptr), m_currentDevice(nullptr)
{
    InitTexture(buf, bufSize, width, height, imgFormat, arraySize, mipLevels);
}

CTexture::CTexture(ID3D11Device* const device, const char* const buf, const size_t bufSize, const size_t width, const size_t height, const DXGI_FORMAT imgFormat, const size_t arraySize, const size_t mipLevels)
    : m_width(width), m_height(height), m_texture(nullptr), m_shaderResourceView(nullptr), m_currentDevice(nullptr)
{
    InitTexture(buf, bufSize, width, height, imgFormat, arraySize, mipLevels);
    if (device != nullptr)
        CreateShaderResourceView(device);
}

CTexture::CTexture(void* scratchImg, ID3D11Device* const device)
    : m_width(0), m_height(0), m_texture(scratchImg), m_shaderResourceView(nullptr), m_currentDevice(nullptr)
{
    DirectX::ScratchImage* scratch = reinterpret_cast<DirectX::ScratchImage*>(scratchImg);
    const DirectX::TexMetadata& meta = scratch->GetMetadata();

    m_width = meta.width;
    m_height = meta.height;

    if (device != nullptr)
        CreateShaderResourceView(device);
}

CTexture::~CTexture()
{
    if (m_texture)
    {
        delete ToScratchImage;
    }
    m_texture = nullptr;

    DX_RELEASE_PTR(m_shaderResourceView);
}

void CTexture::InitTexture(const char* const buf, const size_t bufSize, const size_t width, const size_t height, const DXGI_FORMAT imgFormat, const size_t arraySize, const size_t mipLevels)
{
    m_texture = new DirectX::ScratchImage();

    DirectX::TexMetadata data = {};
    data.width = width;
    data.height = height;
    data.depth = 1;
    data.arraySize = arraySize;
    data.format = imgFormat;
    data.mipLevels = mipLevels;
    data.dimension = DirectX::TEX_DIMENSION_TEXTURE2D;

    ToScratchImage->Initialize(data);
    if (buf)
        CopyRawToTexture(buf, bufSize * arraySize);
}

const size_t CTexture::GetSlicePitch() const
{
    return ToScratchImage->GetImages()->slicePitch;
}

uint8_t* CTexture::GetPixels()
{
    return ToScratchImage->GetImages()->pixels;
}

const uint8_t* CTexture::GetPixels() const
{
    return ToScratchImage->GetImages()->pixels;
}

void CTexture::CopyRawToTexture(const char* const buf, const size_t bufSize)
{
    std::memcpy(ToScratchImage->GetImages()->pixels, buf, std::min(bufSize, ToScratchImage->GetPixelsSize()));
}

void CTexture::CopySourceTextureSlice(CTexture* const src, const size_t x, const size_t y, const size_t w, const size_t h, const size_t offsetX, const size_t offsetY)
{
    DirectX::CopyRectangle(*reinterpret_cast<DirectX::ScratchImage*>(src->GetTexture())->GetImage(0, 0, 0), { x, y, w, h }, *ToScratchImage->GetImage(0, 0, 0), DirectX::TEX_FILTER_DEFAULT, offsetX, offsetY);
}

bool CTexture::CreateShaderResourceView(ID3D11Device* const device)
{
    if (device == nullptr or m_texture == nullptr or not device->hasGlContext)
        return false;

    m_currentDevice = device;
    DX_RELEASE_PTR(m_shaderResourceView);

    DirectX::ScratchImage const *srcScratch = ToScratchImage;
    DirectX::Image const *topMip = srcScratch->GetImage(0, 0, 0);
    if (topMip == nullptr)
        return false;

    DXGI_FORMAT const srcFmt = srcScratch->GetMetadata().format;
    bool const isSrgb = DirectX::IsSRGB(srcFmt);
    DXGI_FORMAT const targetRgbaFmt = isSrgb ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM;

    DirectX::ScratchImage converted;
    DirectX::Image const *rgbaImg = topMip;

    if (DirectX::IsCompressed(srcFmt))
    {
        if (FAILED(DirectX::Decompress(*topMip, targetRgbaFmt, converted)))
            return false;
        rgbaImg = converted.GetImage(0, 0, 0);
    }
    else if (srcFmt != DXGI_FORMAT_R8G8B8A8_UNORM and srcFmt != DXGI_FORMAT_R8G8B8A8_UNORM_SRGB)
    {
        if (FAILED(DirectX::Convert(*topMip, targetRgbaFmt, DirectX::TEX_FILTER_DEFAULT, DirectX::TEX_THRESHOLD_DEFAULT, converted)))
            return false;
        rgbaImg = converted.GetImage(0, 0, 0);
    }

    if (rgbaImg == nullptr or rgbaImg->pixels == nullptr)
        return false;

    std::size_t const tightPitch = rgbaImg->width * 4u;
    if (rgbaImg->rowPitch == tightPitch)
    {
        return SUCCEEDED(CreateOpenGLSRVFromRGBA8(device, rgbaImg->pixels, rgbaImg->width, rgbaImg->height, isSrgb, &m_shaderResourceView));
    }

    std::vector<std::uint8_t> tightPixels(tightPitch * rgbaImg->height);
    for (std::size_t row = 0; row < rgbaImg->height; ++row)
    {
        std::memcpy(tightPixels.data() + row * tightPitch, rgbaImg->pixels + row * rgbaImg->rowPitch, tightPitch);
    }
    return SUCCEEDED(CreateOpenGLSRVFromRGBA8(device, tightPixels.data(), rgbaImg->width, rgbaImg->height, isSrgb, &m_shaderResourceView));
}

ID3D11ShaderResourceView* const CTexture::GetSRV()
{
    if (g_dxHandler->GetDevice() == m_currentDevice && m_shaderResourceView != nullptr)
        return m_shaderResourceView;

    DX_RELEASE_PTR(m_shaderResourceView);
    if (g_dxHandler->GetDevice() != nullptr)
        CreateShaderResourceView(g_dxHandler->GetDevice());

    return m_shaderResourceView;
}

bool CTexture::ExportAsPng(const std::filesystem::path& exportPath)
{
    if (!IsValid32bppFormat())
    {
        const DXGI_FORMAT convertFormat = DirectX::IsSRGB(ToScratchImage->GetMetadata().format)
            ? DXGI_FORMAT_B8G8R8A8_UNORM_SRGB
            : DXGI_FORMAT_B8G8R8A8_UNORM;
        if (!ConvertToFormat(convertFormat))
        {
            assertm(false, "Converting the texture format failed.");
            return false;
        }
    }

    const HRESULT res = DirectX::SaveToPNGFile(
        *ToScratchImage->GetImages(),
        DirectX::PNG_FLAGS::PNG_FLAGS_FORCE_SRGB,
        exportPath.wstring().c_str());

    return SUCCEEDED(res);
}

bool CTexture::ExportAsDds(const std::filesystem::path& exportPath)
{
    return SUCCEEDED(DirectX::SaveToDDSFile(
        ToScratchImage->GetImages(),
        ToScratchImage->GetImageCount(),
        ToScratchImage->GetMetadata(),
        DirectX::DDS_FLAGS::DDS_FLAGS_NONE,
        exportPath.wstring().c_str()));
}

bool CTexture::ConvertToFormat(const DXGI_FORMAT format)
{
    if (ToScratchImage->GetMetadata().format == format)
        return true;

    DXGI_FORMAT decompressFormat = DXGI_FORMAT::DXGI_FORMAT_UNKNOWN;
    if (!DirectX::IsCompressed(format))
        decompressFormat = format;

    const size_t imgCount = ToScratchImage->GetImageCount();

    if (DirectX::IsCompressed(ToScratchImage->GetMetadata().format))
    {
        auto tempImage = std::make_unique<DirectX::ScratchImage>();
        const HRESULT res = DirectX::Decompress(ToScratchImage->GetImages(), imgCount, ToScratchImage->GetMetadata(), decompressFormat, *tempImage);
        if (SUCCEEDED(res))
        {
            delete ToScratchImage;
            m_texture = tempImage.release();
        }
        else
        {
            assertm(false, "Decompress failed.");
            return false;
        }
    }

    if (DirectX::IsCompressed(format))
    {
        auto tempImage = std::make_unique<DirectX::ScratchImage>();
        const HRESULT res = DirectX::Compress(ToScratchImage->GetImages(), imgCount, ToScratchImage->GetMetadata(), format, DirectX::TEX_COMPRESS_FLAGS::TEX_COMPRESS_DEFAULT, DirectX::TEX_THRESHOLD_DEFAULT, *tempImage);
        if (SUCCEEDED(res))
        {
            delete ToScratchImage;
            m_texture = tempImage.release();
        }
        else
        {
            assertm(false, "Compress failed.");
            return false;
        }
    }
    else if (ToScratchImage->GetMetadata().format != format)
    {
        auto tempImage = std::make_unique<DirectX::ScratchImage>();
        const HRESULT res = DirectX::Convert(ToScratchImage->GetImages(), imgCount, ToScratchImage->GetMetadata(), format, DirectX::TEX_FILTER_FLAGS::TEX_FILTER_DEFAULT, DirectX::TEX_THRESHOLD_DEFAULT, *tempImage);
        if (SUCCEEDED(res))
        {
            delete ToScratchImage;
            m_texture = tempImage.release();
        }
        else
        {
            assertm(false, "Convert failed.");
            return false;
        }
    }

    return true;
}

const size_t CTexture::GetBpp(const DXGI_FORMAT format)
{
    return DirectX::BitsPerPixel(format);
}

const size_t CTexture::GetPixelBlock(const DXGI_FORMAT format)
{
    if ((format >= DXGI_FORMAT_BC1_TYPELESS && format <= DXGI_FORMAT_BC5_SNORM) || (format >= DXGI_FORMAT_BC6H_TYPELESS && format <= DXGI_FORMAT_BC7_UNORM_SRGB))
        return 4;

    return 1;
}

const int CTexture::Morton(uint32_t i, uint32_t sx, uint32_t sy)
{
    int v0 = 1;
    int v1 = 1;
    int v2 = static_cast<int>(i);
    int v3 = static_cast<int>(sx);
    int v4 = static_cast<int>(sy);
    int v5 = 0;
    int v6 = 0;
    while (v3 > 1 || v4 > 1)
    {
        if (v3 > 1)
        {
            v5 += v1 * (v2 & 1);
            v2 >>= 1;
            v1 *= 2;
            v3 >>= 1;
        }
        if (v4 > 1)
        {
            v6 += v0 * (v2 & 1);
            v2 >>= 1;
            v0 *= 2;
            v4 >>= 1;
        }
    }
    return v6 * static_cast<int>(sx) + v5;
}

inline float GetNormalZFromXY(const float x, const float y)
{
    const float xm = (2.0f * x) - 1.0f;
    const float ym = (2.0f * y) - 1.0f;

    const float a = 1.f - (xm * xm) - (ym * ym);
    if (a < 0.0f)
        return 0.5f;

    const float sq = sqrtf(a);
    return (sq / 2.0f) + 0.5f;
}

void CTexture::ConvertNormalOpenDX()
{
    const DXGI_FORMAT format = ToScratchImage->GetMetadata().format;
    if (format > DXGI_FORMAT::DXGI_FORMAT_BC5_SNORM || format < DXGI_FORMAT::DXGI_FORMAT_BC5_TYPELESS)
        return;

    ConvertToFormat(DXGI_FORMAT::DXGI_FORMAT_R8G8B8A8_UNORM);

    for (size_t i = 0; i < (ToScratchImage->GetPixelsSize()); i += 4)
    {
        uint8_t* pixels = &GetPixels()[i];
        const float x = static_cast<float>(pixels[0]) / 255.0f;
        const float y = static_cast<float>(pixels[1]) / 255.0f;
        const float z = GetNormalZFromXY(x, y);
        pixels[2] = static_cast<uint8_t>(z * 255.0f);
    }
}

void CTexture::ConvertNormalOpenGL()
{
    const DXGI_FORMAT format = ToScratchImage->GetMetadata().format;
    if (format > DXGI_FORMAT::DXGI_FORMAT_BC5_SNORM || format < DXGI_FORMAT::DXGI_FORMAT_BC5_TYPELESS)
        return;

    ConvertToFormat(DXGI_FORMAT::DXGI_FORMAT_R8G8B8A8_UNORM);

    for (size_t i = 0; i < (ToScratchImage->GetPixelsSize()); i += 4)
    {
        uint8_t* pixels = &GetPixels()[i];
        const float x = static_cast<float>(pixels[0]) / 255.0f;
        const float y = static_cast<float>(255 - pixels[1]) / 255.0f;
        const float z = GetNormalZFromXY(x, y);
        pixels[1] = static_cast<uint8_t>(y * 255.0f);
        pixels[2] = static_cast<uint8_t>(z * 255.0f);
    }
}

bool CTexture::IsValid32bppFormat()
{
    const DXGI_FORMAT format = ToScratchImage->GetMetadata().format;
    switch (format)
    {
    case DXGI_FORMAT::DXGI_FORMAT_R8G8B8A8_UNORM:
    case DXGI_FORMAT::DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:
    case DXGI_FORMAT::DXGI_FORMAT_B8G8R8A8_UNORM:
    case DXGI_FORMAT::DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:
    case DXGI_FORMAT::DXGI_FORMAT_B8G8R8X8_UNORM:
    case DXGI_FORMAT::DXGI_FORMAT_B8G8R8X8_UNORM_SRGB:
        return true;
    default:
        return false;
    }
}

void CDXCamera::AddRotation(float yaw, float pitch, float roll)
{
    rotation.y += yaw;
    if (rotation.y > XM_PI)
        rotation.y -= 2.f * XM_PI;
    if (rotation.y < -XM_PI)
        rotation.y += 2.f * XM_PI;

    rotation.x = std::clamp(rotation.x + pitch, -DEG2RAD(89.5f), DEG2RAD(89.5f));
    rotation.z += roll;
}

#if (PREVIEW_FIRST_PERSON)
XMMATRIX CDXCamera::GetViewMatrix()
{
    const XMMATRIX rotMatrix = XMMatrixRotationRollPitchYaw(rotation.x, rotation.y, rotation.z);
    target = XMVector3TransformCoord(XMVectorSet(0, 0, 1, 0), rotMatrix);
    up = XMVector3TransformCoord(XMVectorSet(0, 1, 0, 0), rotMatrix);
    target = XMVectorAdd(position.AsXMVector(), target);
    return XMMatrixLookAtLH(position.AsXMVector(), target, up);
}
#else
XMMATRIX CDXCamera::GetViewMatrix()
{
    Vector ttarget = { 0, 0, 0 };
    XMVECTOR cameraPos = XMVectorSet(
        ttarget.x + distanceToPivot * cosf(rotation.x) * sinf(rotation.y),
        ttarget.y + distanceToPivot * sinf(rotation.x),
        ttarget.z + distanceToPivot * cosf(rotation.x) * cosf(rotation.y),
        0.0f
    );
    XMVECTOR focusPos = XMVectorSet(ttarget.x, ttarget.y, ttarget.z, 0.0f);
    XMVECTOR upDir = XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f);

    return XMMatrixLookAtLH(cameraPos, focusPos, upDir);
}
#endif

bool CDXParentHandler::GetWindowSize(LONG* width, LONG* height)
{
#if !defined(BUILD_NOGUI)
    if (m_windowHandle != nullptr)
    {
        int w = 0;
        int h = 0;
        SDL_GetWindowSizeInPixels(m_windowHandle, &w, &h);
        if (width)
            *width = w;
        if (height)
            *height = h;
        return true;
    }
#endif
    if (width)
        *width = 1336;
    if (height)
        *height = 768;
    return false;
}

bool CDXParentHandler::SetupAdapters()
{
    m_numAdapters = 1;
    m_ppAdapters = new IDXGIAdapter1*[1];
    m_ppAdapters[0] = new IDXGIAdapter1();
    return true;
}

bool CDXParentHandler::SetupMonitors()
{
    m_numMonitors = 1u;
    m_pMonitors = new MonitorAdapter_t[1];
    m_pMonitors[0].m_pAdapter = m_ppAdapters[0];
    m_pMonitors[0].m_pMonitor = reinterpret_cast<HMONITOR>(static_cast<std::uintptr_t>(1u));
    m_activeMonitor = 0u;
    return true;
}

bool CDXParentHandler::MonitorExists(HMONITOR hmonitor, size_t& index)
{
    for (index = 0; index < m_numMonitors; ++index)
    {
        if (m_pMonitors[index].m_pMonitor == hmonitor)
            return true;
        if (!m_pMonitors[index].m_pMonitor)
            break;
    }
    return false;
}

bool CDXParentHandler::SetActiveMonitor()
{
    return true;
}

bool CDXParentHandler::SetupSwapchain()
{
#if !defined(BUILD_NOGUI)
    if (m_windowHandle == nullptr)
        return false;

    auto *device = new ID3D11Device();
    device->hasGlContext = true;
    auto *ctx = new ID3D11DeviceContext(true);
    auto *swap = new IDXGISwapChain();
    swap->window = m_windowHandle;

    LONG w = 1336;
    LONG h = 768;
    GetWindowSize(&w, &h);
    swap->width = static_cast<std::uint32_t>(std::max<LONG>(w, 1));
    swap->height = static_cast<std::uint32_t>(std::max<LONG>(h, 1));

    m_pDevice = device;
    m_pDeviceContext = ctx;
    m_pSwapChain = swap;
    return true;
#else
    return false;
#endif
}

bool CDXParentHandler::SetupDeviceD3D()
{
    assertm((m_windowHandle != nullptr), "Didn't initialize window handle.");
    assertm((m_pDevice == nullptr), "DX device was already setup.");

    m_ppAdapters = nullptr;
    m_numAdapters = 0;
    m_pMonitors = nullptr;
    m_numMonitors = 0;
    m_activeMonitor = 0;
    m_pDepthStencilView = nullptr;
    m_pDepthBuffer = nullptr;
    m_pDepthStencilStateNoDepthTest = nullptr;
    m_pDepthStencilState = nullptr;
    m_pRasterizerStateWF = nullptr;
    m_pSamplerState = nullptr;
    m_pSamplerCmpState = nullptr;
    m_shadowMapTex = nullptr;
    m_shadowMapTexSRV = nullptr;
    m_cloudMask = nullptr;
    m_cloudMaskSRV = nullptr;
    m_CSMDepthAtlasSampler = nullptr;
    m_CSMDepthAtlasSamplerSRV = nullptr;
    m_staticShadowTexture = nullptr;
    m_staticShadowTextureSRV = nullptr;
    m_previewState = {};

    SetupAdapters();
    SetupMonitors();
    SetActiveMonitor();

    if (!SetupSwapchain())
        return false;

    LONG width = 1336;
    LONG height = 768;
    GetWindowSize(&width, &height);

    if (!CreateMainView(static_cast<uint16_t>(width), static_cast<uint16_t>(height)))
        return false;

    if (!CreateMisc())
        return false;

    return true;
}

bool CDXParentHandler::CreateMainView(const uint16_t w, const uint16_t h)
{
    UNUSED(w);
    UNUSED(h);
    ID3D11Texture2D* pBackBuffer = nullptr;
    if (FAILED(m_pSwapChain->GetBuffer(0u, &pBackBuffer)))
    {
        assertm(false, "Failed to get swapchain buffer.");
        return false;
    }

    if (FAILED(m_pDevice->CreateRenderTargetView(pBackBuffer, nullptr, &m_pMainView)))
    {
        pBackBuffer->Release();
        assertm(false, "Failed to create render target view.");
        return false;
    }

    DX_RELEASE_PTR(m_pDepthBuffer);
    DX_RELEASE_PTR(m_pDepthStencilView);
    this->CreateDepthBuffer(pBackBuffer, &m_pDepthBuffer, &m_pDepthStencilView);

    if (!m_pRasterizerState)
    {
        D3D11_RASTERIZER_DESC desc = {};
        desc.FillMode = D3D11_FILL_SOLID;
        desc.CullMode = D3D11_CULL_NONE;

        if (FAILED(m_pDevice->CreateRasterizerState(&desc, &m_pRasterizerState)))
            return false;

        desc.FillMode = D3D11_FILL_WIREFRAME;
        if (FAILED(m_pDevice->CreateRasterizerState(&desc, &m_pRasterizerStateWF)))
            return false;
    }

    if (!m_pDepthStencilState)
    {
        D3D11_DEPTH_STENCIL_DESC desc = {};
        desc.DepthEnable = true;
        desc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
        desc.DepthFunc = D3D11_COMPARISON_GREATER;
        m_pDevice->CreateDepthStencilState(&desc, &m_pDepthStencilState);
    }

    if (!m_pDepthStencilStateNoDepthTest)
    {
        D3D11_DEPTH_STENCIL_DESC desc = {};
        desc.DepthEnable = false;
        desc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
        desc.DepthFunc = D3D11_COMPARISON_GREATER;
        m_pDevice->CreateDepthStencilState(&desc, &m_pDepthStencilStateNoDepthTest);
    }

    if (!m_pSamplerState)
    {
        D3D11_SAMPLER_DESC desc = {};
        desc.Filter = D3D11_FILTER_ANISOTROPIC;
        desc.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;
        desc.AddressV = D3D11_TEXTURE_ADDRESS_WRAP;
        desc.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
        desc.MipLODBias = 0.f;
        desc.MaxAnisotropy = 16;
        desc.ComparisonFunc = D3D11_COMPARISON_ALWAYS;
        desc.MinLOD = 0.f;
        desc.MaxLOD = D3D11_FLOAT32_MAX;
        m_pDevice->CreateSamplerState(&desc, &m_pSamplerState);
    }

    if (!m_pSamplerCmpState)
    {
        D3D11_SAMPLER_DESC desc = {};
        desc.Filter = D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
        desc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
        desc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
        desc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        desc.MipLODBias = 0.f;
        desc.MaxAnisotropy = 1;
        desc.ComparisonFunc = D3D11_COMPARISON_LESS;
        desc.MinLOD = 0.f;
        desc.MaxLOD = D3D11_FLOAT32_MAX;
        m_pDevice->CreateSamplerState(&desc, &m_pSamplerCmpState);
    }

    pBackBuffer->Release();
    return true;
}

bool CDXParentHandler::CreateViewForSceneWindow(const uint16_t w, const uint16_t h)
{
    uint16_t const safeW = std::max<uint16_t>(w, 1u);
    uint16_t const safeH = std::max<uint16_t>(h, 1u);

    D3D11_TEXTURE2D_DESC textureDesc{};
    textureDesc.Width = safeW;
    textureDesc.Height = safeH;
    textureDesc.MipLevels = 1;
    textureDesc.ArraySize = 1;
    textureDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    textureDesc.SampleDesc.Count = 1;
    textureDesc.Usage = D3D11_USAGE_DEFAULT;
    textureDesc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

    if (FAILED(m_pDevice->CreateTexture2D(&textureDesc, nullptr, &m_previewState.frameBuffer)))
        return false;

    this->renderWidth = safeW;
    this->renderHeight = safeH;

    D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc{};
    srvDesc.Format = textureDesc.Format;
    srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Texture2D.MipLevels = 1;
    srvDesc.Texture2D.MostDetailedMip = 0;

    if (FAILED(m_pDevice->CreateShaderResourceView(m_previewState.frameBuffer, &srvDesc, &m_previewState.frameBufferSRV)))
        return false;

    D3D11_RENDER_TARGET_VIEW_DESC viewDesc{};
    viewDesc.Format = textureDesc.Format;
    viewDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
    viewDesc.Texture2D.MipSlice = 0;

    if (FAILED(m_pDevice->CreateRenderTargetView(m_previewState.frameBuffer, &viewDesc, &m_previewState.previewRTV)))
        return false;

    this->CreateDepthBuffer(m_previewState.frameBuffer, &m_previewState.previewDepthBuffer, &m_previewState.previewDSV);
    UpdateProjectionMatrix();

    return true;
}

void CDXParentHandler::UpdateProjectionMatrix()
{
    float const aspect = (renderHeight > 0u) ? (static_cast<float>(renderWidth) / static_cast<float>(renderHeight)) : 1.0f;
    m_projectionMatrix = XMMatrixPerspectiveFovLH(
        0.25f * XM_PI,
        aspect,
        g_PreviewSettings.previewCullDistance, 0.1f);
}

bool CDXParentHandler::CreateDepthBuffer(ID3D11Texture2D* const frameBuffer, ID3D11Texture2D** depthBuffer, ID3D11DepthStencilView** depthStencilView)
{
    assert(depthBuffer);
    assert(depthStencilView);
    D3D11_TEXTURE2D_DESC depthBufferDesc = {};
    frameBuffer->GetDesc(&depthBufferDesc);
    depthBufferDesc.Format = DXGI_FORMAT_R32_TYPELESS;
    depthBufferDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;

    HRESULT hr = m_pDevice->CreateTexture2D(&depthBufferDesc, nullptr, depthBuffer);
    if (FAILED(hr) || !*depthBuffer)
        return false;

    if (frameBuffer->isDefaultBackbuffer)
        (*depthBuffer)->isDefaultBackbuffer = true;

    D3D11_DEPTH_STENCIL_VIEW_DESC depthStencilViewDesc = {};
    depthStencilViewDesc.Format = DXGI_FORMAT_D32_FLOAT;
    depthStencilViewDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
    depthStencilViewDesc.Texture2D.MipSlice = 0u;

    hr = m_pDevice->CreateDepthStencilView(*depthBuffer, &depthStencilViewDesc, depthStencilView);
    return SUCCEEDED(hr);
}

bool CDXParentHandler::CreateMisc()
{
    assertm(!m_pShaderManager, "Shader Manager already exists.");

    m_pShaderManager = new CDXShaderManager();
    m_pCamera = new CDXCamera();
    m_pCamera->bufCommonPerCamera = nullptr;
    m_pCamera->position = Vector(0, 0, -50.f);

    if (!GenerateTexture2D(UINT32_MAX, sizeof(uint32_t), DXGI_FORMAT_R8G8B8A8_UNORM, 256, 256, 1, 0, true, &m_CubemapTex, &m_CubemapTexSRV))
        return false;
    if (!GenerateTexture2D(UINT32_MAX, sizeof(uint32_t), DXGI_FORMAT_R8G8B8A8_UNORM, 1, 1, 1, 0, false, &m_shadowMapTex, &m_shadowMapTexSRV))
        return false;
    if (!GenerateTexture2D(UINT32_MAX, sizeof(uint32_t), DXGI_FORMAT_R8G8B8A8_UNORM, 1, 1, 1, 0, false, &m_cloudMask, &m_cloudMaskSRV))
        return false;
    if (!GenerateTexture2D(0u, sizeof(uint32_t), DXGI_FORMAT_R24G8_TYPELESS, 1, 1, 1, 0, false, &m_CSMDepthAtlasSampler, &m_CSMDepthAtlasSamplerSRV))
        return false;
    if (!GenerateTexture2D(UINT32_MAX, sizeof(uint16_t), DXGI_FORMAT_R16_TYPELESS, 1, 1, 1, 0, false, &m_staticShadowTexture, &m_staticShadowTextureSRV))
        return false;

    auto& grid = this->GetScene().previewGrid;
    grid.vertexBuffer = nullptr;
    grid.CreateBuffers(m_pDevice);
    grid.vertexShader = m_pShaderManager->LoadShaderFromString("preview/prim_vs", s_PrimitiveVertexShader, eShaderType::Vertex, s_PrimitiveInputLayout, static_cast<UINT>(std::size(s_PrimitiveInputLayout)));
    grid.pixelShader = m_pShaderManager->LoadShaderFromString("preview/prim_ps", s_PrimitivePixelShader, eShaderType::Pixel);

    return true;
}

void CDXParentHandler::CleanupD3D()
{
    CleanupForPreviewResize();

    DX_RELEASE_PTR(m_pMainView);
    DX_RELEASE_PTR(m_pDepthStencilView);
    DX_RELEASE_PTR(m_pDepthBuffer);
    DX_RELEASE_PTR(m_pDepthStencilState);
    DX_RELEASE_PTR(m_pDepthStencilStateNoDepthTest);
    DX_RELEASE_PTR(m_pRasterizerState);
    DX_RELEASE_PTR(m_pRasterizerStateWF);
    DX_RELEASE_PTR(m_pSamplerState);
    DX_RELEASE_PTR(m_pSamplerCmpState);

    DX_RELEASE_PTR(m_CubemapTexSRV);
    DX_RELEASE_PTR(m_CubemapTex);
    DX_RELEASE_PTR(m_shadowMapTexSRV);
    DX_RELEASE_PTR(m_shadowMapTex);
    DX_RELEASE_PTR(m_cloudMaskSRV);
    DX_RELEASE_PTR(m_cloudMask);
    DX_RELEASE_PTR(m_CSMDepthAtlasSamplerSRV);
    DX_RELEASE_PTR(m_CSMDepthAtlasSampler);
    DX_RELEASE_PTR(m_staticShadowTextureSRV);
    DX_RELEASE_PTR(m_staticShadowTexture);

    if (m_ppAdapters)
    {
        for (size_t i = 0; i < m_numAdapters; i++)
        {
            DX_RELEASE_PTR(m_ppAdapters[i]);
        }
        delete[] m_ppAdapters;
        m_ppAdapters = nullptr;
    }
    if (m_pMonitors)
    {
        delete[] m_pMonitors;
        m_pMonitors = nullptr;
    }

    delete m_pShaderManager;
    m_pShaderManager = nullptr;
    delete m_pCamera;
    m_pCamera = nullptr;

    DX_RELEASE_PTR(m_pDeviceContext);
    DX_RELEASE_PTR(m_pSwapChain);
    DX_RELEASE_PTR(m_pDevice);
}

void CDXParentHandler::HandleResize(const uint16_t x, const uint16_t y)
{
    if (!m_pSwapChain)
        return;
    DX_RELEASE_PTR(m_pMainView);
    m_pSwapChain->ResizeBuffers(0u, static_cast<uint32_t>(x), static_cast<uint32_t>(y), DXGI_FORMAT_UNKNOWN, 0u);
    CreateMainView(x, y);
}

bool CDXParentHandler::HandleWindowChange(RSXWindow hWnd)
{
    UNUSED(hWnd);
    return true;
}

std::shared_ptr<CTexture> CDXParentHandler::CreateRenderTexture(const char* const buf, const size_t bufSize, const int width, const int height, const DXGI_FORMAT imgFormat, const size_t arraySize, const size_t mipLevels)
{
    return std::make_shared<CTexture>(m_pDevice, buf, bufSize, static_cast<size_t>(width), static_cast<size_t>(height), imgFormat, arraySize, mipLevels);
}

void CDXCamera::Move(float dt)
{
    const float yaw = this->rotation.y;
    const float x = sinf(yaw);
    const float z = cosf(yaw);
    const float nx = sinf(DEG2RAD(90) - yaw);
    const float nz = cosf(DEG2RAD(90) - yaw);

    Vector& pos = this->position;
    float moveSpeed = g_PreviewSettings.previewMovementSpeed;

    if (g_pInput->GetKeyState(CInput::KeyCode_t::KEY_CONTROL))
        moveSpeed = moveSpeed * PREVIEW_SPEED_MULT;

    if (g_pInput->GetKeyState(CInput::KeyCode_t::KEY_SPACE))
        pos.y += moveSpeed * dt;

    if (g_pInput->IsShiftPressed())
        pos.y -= moveSpeed * dt;

    if (g_pInput->GetKeyState(CInput::KeyCode_t::KEY_W))
    {
        pos.x += moveSpeed * dt * x;
        pos.z += moveSpeed * dt * z;
    }
    if (g_pInput->GetKeyState(CInput::KeyCode_t::KEY_A))
    {
        pos.x += moveSpeed * dt * -nx;
        pos.z += moveSpeed * dt * nz;
    }
    if (g_pInput->GetKeyState(CInput::KeyCode_t::KEY_S))
    {
        pos.x -= moveSpeed * dt * x;
        pos.z -= moveSpeed * dt * z;
    }
    if (g_pInput->GetKeyState(CInput::KeyCode_t::KEY_D))
    {
        pos.x -= moveSpeed * dt * -nx;
        pos.z -= moveSpeed * dt * nz;
    }
}

void CDXCamera::UpdateCommonCameraData()
{
    CBufCommonPerCamera& data = commonCameraData;

    data.c_cameraOrigin = this->position;
    data.c_cameraRelativeToClipPrevFrame = data.c_cameraRelativeToClip;

    const XMMATRIX view = g_dxHandler->GetCamera()->GetViewMatrix();
    const XMMATRIX proj = g_dxHandler->GetProjMatrix();
    XMStoreFloat4x4(&data.c_cameraRelativeToClip, XMMatrixMultiply(view, proj));

    data.c_cameraOriginPrevFrame = this->position;
    data.c_frameNum++;
    data.c_clipPlane = { NAN, NAN, NAN, NAN };
    data.c_skyColor = { 0.15321f, 0.16049f, 0.17255f };
    data.c_envMapLightScale = 1.f;
    data.c_sunColor = { 2.23922f, 2.08272f, 1.80694f };
    data.c_maxLightingValue = 5.f;
    data.c_minShadowVariance = 1e-05f;
    data.c_zNear = 1.f;
    data.c_viewportMinMaxZ = float2(0.f, 1.f);
    data.c_viewportBias = float2(0.f, 0.f);
    data.c_viewportScale = float2(1.f, 1.f);
    data.c_rcpViewportScale = float2(1.f, 1.f);
    data.c_framebufferViewportScale = float2(1.f, 1.f);
    data.c_rcpFramebufferViewportScale = float2(1.f, 1.f);
    data.c_separateIndirectDiffuse = 0;
    data.c_cloudRelConst = float2(0.5f, -2579.50f);
    data.c_cloudRelForX = float2(0.5f, 0.f);
    data.c_cloudRelForY = float2(0.f, -0.5f);
    data.c_cloudRelForZ = float2(0.f, 0.f);

    LONG w = 1336;
    LONG h = 768;
    g_dxHandler->GetWindowSize(&w, &h);
    data.c_renderTargetSize = float2(static_cast<float>(w), static_cast<float>(h));
    data.c_rcpRenderTargetSize = float2(1.f / std::max(data.c_renderTargetSize.x, 1.f), 1.f / std::max(data.c_renderTargetSize.y, 1.f));

    data.c_cameraLenY = 9.7f;
    data.c_cameraRcpLenY = 1.f / data.c_cameraLenY;
}

void CDXCamera::CommitCameraDataBufferUpdates()
{
    this->UpdateCommonCameraData();

    if (!this->bufCommonPerCamera)
    {
        D3D11_BUFFER_DESC desc = {};
        desc.Usage = D3D11_USAGE_DYNAMIC;
        desc.ByteWidth = sizeof(CBufCommonPerCamera);
        desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

        D3D11_SUBRESOURCE_DATA srd{ &this->commonCameraData, 0, 0 };
        if (FAILED(g_dxHandler->GetDevice()->CreateBuffer(&desc, &srd, &bufCommonPerCamera)))
            return;
    }
    else
    {
        ID3D11DeviceContext* const ctx = g_dxHandler->GetDeviceContext();
        D3D11_MAPPED_SUBRESOURCE buf{};
        ctx->Map(this->bufCommonPerCamera, 0, D3D11_MAP_WRITE_DISCARD, 0, &buf);
        memcpy(buf.pData, &this->commonCameraData, sizeof(CBufCommonPerCamera));
        ctx->Unmap(this->bufCommonPerCamera, 0);
    }
}

void CDXDrawData::DrawLine(const Vector& start, const Vector& end, uint32_t col, bool noDepthTest, float width, float duration)
{
    assertm(width == 1.f, "Line thickness is currently not supported");

    const PrimitiveVertex_t verts[] = {
        { start, col },
        { end,   col }
    };

    DXMeshDrawData_DebugPrim_t prim = {};
    prim.visible = true;
    prim.wireframe = false;
    prim.indexed = false;
    prim.noDepthTest = noDepthTest;
    prim.primTopology = D3D11_PRIMITIVE_TOPOLOGY_LINELIST;
    prim.lifeRemaining = duration < 0 ? INFINITY : duration;
    prim.numVertices = static_cast<UINT>(std::size(verts));

    D3D11_BUFFER_DESC desc = {};
    desc.Usage = D3D11_USAGE_DYNAMIC;
    desc.ByteWidth = sizeof(verts);
    desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

    D3D11_SUBRESOURCE_DATA srd{ verts, 0, 0 };
    if (FAILED(g_dxHandler->GetDevice()->CreateBuffer(&desc, &srd, &prim.vertexBuffer)))
        return;

    debugPrims.emplace_back(prim);
}
