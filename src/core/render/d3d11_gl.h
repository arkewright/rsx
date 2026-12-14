#pragma once

#include <core/linux_compat.h>
#include <imgui.h>

#include <atomic>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

struct SDL_Window;

// Platform handle aliases matching Win32 surface signatures
using HMONITOR = void *;
using NativeWindow = SDL_Window *;

#undef HWND
using HWND = SDL_Window *;

constexpr std::uint32_t D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT = 8u;
constexpr std::uint32_t D3D11_APPEND_ALIGNED_ELEMENT = 0xffffffffu;
constexpr float D3D11_FLOAT32_MAX = 3.402823466e+38f;

enum D3D_FEATURE_LEVEL : std::uint32_t
{
    D3D_FEATURE_LEVEL_10_0 = 0xa000,
    D3D_FEATURE_LEVEL_11_0 = 0xb000,
};

enum D3D11_USAGE : std::uint32_t
{
    D3D11_USAGE_DEFAULT = 0,
    D3D11_USAGE_IMMUTABLE = 1,
    D3D11_USAGE_DYNAMIC = 2,
    D3D11_USAGE_STAGING = 3,
};

enum D3D11_BIND_FLAG : std::uint32_t
{
    D3D11_BIND_VERTEX_BUFFER = 0x1u,
    D3D11_BIND_INDEX_BUFFER = 0x2u,
    D3D11_BIND_CONSTANT_BUFFER = 0x4u,
    D3D11_BIND_SHADER_RESOURCE = 0x8u,
    D3D11_BIND_STREAM_OUTPUT = 0x10u,
    D3D11_BIND_RENDER_TARGET = 0x20u,
    D3D11_BIND_DEPTH_STENCIL = 0x40u,
    D3D11_BIND_UNORDERED_ACCESS = 0x80u,
};

enum D3D11_CPU_ACCESS_FLAG : std::uint32_t
{
    D3D11_CPU_ACCESS_WRITE = 0x10000u,
    D3D11_CPU_ACCESS_READ = 0x20000u,
};

enum D3D11_RESOURCE_MISC_FLAG : std::uint32_t
{
    D3D11_RESOURCE_MISC_GENERATE_MIPS = 0x1u,
    D3D11_RESOURCE_MISC_TEXTURECUBE = 0x4u,
    D3D11_RESOURCE_MISC_BUFFER_ALLOW_RAW_VIEWS = 0x20u,
    D3D11_RESOURCE_MISC_BUFFER_STRUCTURED = 0x40u,
};

enum D3D11_MAP : std::uint32_t
{
    D3D11_MAP_READ = 1,
    D3D11_MAP_WRITE = 2,
    D3D11_MAP_READ_WRITE = 3,
    D3D11_MAP_WRITE_DISCARD = 4,
    D3D11_MAP_WRITE_NO_OVERWRITE = 5,
};

enum D3D_PRIMITIVE_TOPOLOGY : std::uint32_t
{
    D3D_PRIMITIVE_TOPOLOGY_UNDEFINED = 0,
    D3D_PRIMITIVE_TOPOLOGY_POINTLIST = 1,
    D3D_PRIMITIVE_TOPOLOGY_LINELIST = 2,
    D3D_PRIMITIVE_TOPOLOGY_LINESTRIP = 3,
    D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST = 4,
    D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP = 5,
    D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED = D3D_PRIMITIVE_TOPOLOGY_UNDEFINED,
    D3D11_PRIMITIVE_TOPOLOGY_POINTLIST = D3D_PRIMITIVE_TOPOLOGY_POINTLIST,
    D3D11_PRIMITIVE_TOPOLOGY_LINELIST = D3D_PRIMITIVE_TOPOLOGY_LINELIST,
    D3D11_PRIMITIVE_TOPOLOGY_LINESTRIP = D3D_PRIMITIVE_TOPOLOGY_LINESTRIP,
    D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST = D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST,
    D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP = D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP,
};

enum D3D11_INPUT_CLASSIFICATION : std::uint32_t
{
    D3D11_INPUT_PER_VERTEX_DATA = 0,
    D3D11_INPUT_PER_INSTANCE_DATA = 1,
};

enum D3D11_FILL_MODE : std::uint32_t
{
    D3D11_FILL_WIREFRAME = 2,
    D3D11_FILL_SOLID = 3,
};

enum D3D11_CULL_MODE : std::uint32_t
{
    D3D11_CULL_NONE = 1,
    D3D11_CULL_FRONT = 2,
    D3D11_CULL_BACK = 3,
};

enum D3D11_COMPARISON_FUNC : std::uint32_t
{
    D3D11_COMPARISON_NEVER = 1,
    D3D11_COMPARISON_LESS = 2,
    D3D11_COMPARISON_EQUAL = 3,
    D3D11_COMPARISON_LESS_EQUAL = 4,
    D3D11_COMPARISON_GREATER = 5,
    D3D11_COMPARISON_NOT_EQUAL = 6,
    D3D11_COMPARISON_GREATER_EQUAL = 7,
    D3D11_COMPARISON_ALWAYS = 8,
};

enum D3D11_DEPTH_WRITE_MASK : std::uint32_t
{
    D3D11_DEPTH_WRITE_MASK_ZERO = 0,
    D3D11_DEPTH_WRITE_MASK_ALL = 1,
};

enum D3D11_FILTER : std::uint32_t
{
    D3D11_FILTER_MIN_MAG_MIP_POINT = 0,
    D3D11_FILTER_MIN_MAG_MIP_LINEAR = 0x15,
    D3D11_FILTER_ANISOTROPIC = 0x55,
    D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT = 0x94,
};

enum D3D11_TEXTURE_ADDRESS_MODE : std::uint32_t
{
    D3D11_TEXTURE_ADDRESS_WRAP = 1,
    D3D11_TEXTURE_ADDRESS_MIRROR = 2,
    D3D11_TEXTURE_ADDRESS_CLAMP = 3,
    D3D11_TEXTURE_ADDRESS_BORDER = 4,
    D3D11_TEXTURE_ADDRESS_MIRROR_ONCE = 5,
};

enum D3D11_CLEAR_FLAG : std::uint32_t
{
    D3D11_CLEAR_DEPTH = 0x1u,
    D3D11_CLEAR_STENCIL = 0x2u,
};

enum D3D_SRV_DIMENSION : std::uint32_t
{
    D3D_SRV_DIMENSION_UNKNOWN = 0,
    D3D_SRV_DIMENSION_BUFFER = 1,
    D3D_SRV_DIMENSION_TEXTURE1D = 2,
    D3D_SRV_DIMENSION_TEXTURE1DARRAY = 3,
    D3D_SRV_DIMENSION_TEXTURE2D = 4,
    D3D_SRV_DIMENSION_TEXTURE2DARRAY = 5,
    D3D_SRV_DIMENSION_TEXTURE2DMS = 6,
    D3D_SRV_DIMENSION_TEXTURE2DMSARRAY = 7,
    D3D_SRV_DIMENSION_TEXTURE3D = 8,
    D3D_SRV_DIMENSION_TEXTURECUBE = 9,
    D3D_SRV_DIMENSION_TEXTURECUBEARRAY = 10,
    D3D_SRV_DIMENSION_BUFFEREX = 11,
    D3D11_SRV_DIMENSION_UNKNOWN = D3D_SRV_DIMENSION_UNKNOWN,
    D3D11_SRV_DIMENSION_BUFFER = D3D_SRV_DIMENSION_BUFFER,
    D3D11_SRV_DIMENSION_TEXTURE2D = D3D_SRV_DIMENSION_TEXTURE2D,
    D3D11_SRV_DIMENSION_TEXTURE2DARRAY = D3D_SRV_DIMENSION_TEXTURE2DARRAY,
    D3D11_SRV_DIMENSION_TEXTURECUBE = D3D_SRV_DIMENSION_TEXTURECUBE,
    D3D11_SRV_DIMENSION_TEXTURECUBEARRAY = D3D_SRV_DIMENSION_TEXTURECUBEARRAY,
};
using D3D10_SRV_DIMENSION = D3D_SRV_DIMENSION;
using D3D11_SRV_DIMENSION = D3D_SRV_DIMENSION;

enum D3D11_RTV_DIMENSION : std::uint32_t
{
    D3D11_RTV_DIMENSION_UNKNOWN = 0,
    D3D11_RTV_DIMENSION_TEXTURE2D = 4,
};

enum D3D11_DSV_DIMENSION : std::uint32_t
{
    D3D11_DSV_DIMENSION_UNKNOWN = 0,
    D3D11_DSV_DIMENSION_TEXTURE2D = 3,
};

// Exact D3D11 blend enums matching material.h / dxutils.h inspector tables
enum D3D11_BLEND : std::uint32_t
{
    D3D11_BLEND_ZERO = 1,
    D3D11_BLEND_ONE = 2,
    D3D11_BLEND_SRC_COLOR = 3,
    D3D11_BLEND_INV_SRC_COLOR = 4,
    D3D11_BLEND_SRC_ALPHA = 5,
    D3D11_BLEND_INV_SRC_ALPHA = 6,
    D3D11_BLEND_DEST_ALPHA = 7,
    D3D11_BLEND_INV_DEST_ALPHA = 8,
    D3D11_BLEND_DEST_COLOR = 9,
    D3D11_BLEND_INV_DEST_COLOR = 10,
    D3D11_BLEND_SRC_ALPHA_SAT = 11,
    D3D11_BLEND_BLEND_FACTOR = 14,
    D3D11_BLEND_INV_BLEND_FACTOR = 15,
    D3D11_BLEND_SRC1_COLOR = 16,
    D3D11_BLEND_INV_SRC1_COLOR = 17,
    D3D11_BLEND_SRC1_ALPHA = 18,
    D3D11_BLEND_INV_SRC1_ALPHA = 19,
};

enum D3D11_BLEND_OP : std::uint32_t
{
    D3D11_BLEND_OP_ADD = 1,
    D3D11_BLEND_OP_SUBTRACT = 2,
    D3D11_BLEND_OP_REV_SUBTRACT = 3,
    D3D11_BLEND_OP_MIN = 4,
    D3D11_BLEND_OP_MAX = 5,
};

// Exact DXBC RDEF shader reflection enums (32-bit wire layout in shader.h)
enum D3D_SHADER_INPUT_TYPE : std::uint32_t
{
    D3D_SIT_CBUFFER = 0,
    D3D_SIT_TBUFFER = 1,
    D3D_SIT_TEXTURE = 2,
    D3D_SIT_SAMPLER = 3,
    D3D_SIT_UAV_RWTYPED = 4,
    D3D_SIT_STRUCTURED = 5,
    D3D_SIT_UAV_RWSTRUCTURED = 6,
    D3D_SIT_BYTEADDRESS = 7,
    D3D_SIT_UAV_RWBYTEADDRESS = 8,
    D3D_SIT_UAV_APPEND_STRUCTURED = 9,
    D3D_SIT_UAV_CONSUME_STRUCTURED = 10,
    D3D_SIT_UAV_RWSTRUCTURED_WITH_COUNTER = 11,
    D3D10_SIT_CBUFFER = D3D_SIT_CBUFFER,
    D3D10_SIT_TBUFFER = D3D_SIT_TBUFFER,
    D3D10_SIT_TEXTURE = D3D_SIT_TEXTURE,
    D3D10_SIT_SAMPLER = D3D_SIT_SAMPLER,
};

enum D3D_RESOURCE_RETURN_TYPE : std::uint32_t
{
    D3D_RETURN_TYPE_UNORM = 1,
    D3D_RETURN_TYPE_SNORM = 2,
    D3D_RETURN_TYPE_SINT = 3,
    D3D_RETURN_TYPE_UINT = 4,
    D3D_RETURN_TYPE_FLOAT = 5,
    D3D_RETURN_TYPE_MIXED = 6,
    D3D_RETURN_TYPE_DOUBLE = 7,
    D3D_RETURN_TYPE_CONTINUED = 8,
};

enum D3D_SHADER_INPUT_FLAGS : std::uint32_t
{
    D3D_SIF_USERPACKED = 0x1u,
    D3D_SIF_COMPARISON_SAMPLER = 0x2u,
    D3D_SIF_TEXTURE_COMPONENT_0 = 0x4u,
    D3D_SIF_TEXTURE_COMPONENT_1 = 0x8u,
    D3D_SIF_TEXTURE_COMPONENTS = 0xcu,
    D3D_SIF_UNUSED = 0x10u,
};

enum D3D_SHADER_VARIABLE_TYPE : std::uint32_t
{
    D3D_SVT_VOID = 0,
    D3D_SVT_BOOL = 1,
    D3D_SVT_INT = 2,
    D3D_SVT_FLOAT = 3,
    D3D_SVT_STRING = 4,
    D3D_SVT_TEXTURE = 5,
    D3D_SVT_TEXTURE1D = 6,
    D3D_SVT_TEXTURE2D = 7,
    D3D_SVT_TEXTURE3D = 8,
    D3D_SVT_TEXTURECUBE = 9,
    D3D_SVT_SAMPLER = 10,
    D3D_SVT_UINT = 19,
    D3D_SVT_UINT8 = 20,
    D3D_SVT_DOUBLE = 39,
};

enum D3D10_SHADER_VARIABLE_FLAGS : std::uint32_t
{
    D3D10_SVF_USERPACKED = 1,
    D3D10_SVF_USED = 2,
};

enum D3D10_CBUFFER_TYPE : std::uint32_t
{
    D3D10_CT_CBUFFER = 0,
    D3D10_CT_TBUFFER = 1,
};

enum D3D10_SHADER_CBUFFER_FLAGS : std::uint32_t
{
    D3D10_CBF_USERPACKED = 1,
};

// D3D11 descriptor structs
struct DXGI_SAMPLE_DESC
{
    UINT Count{1};
    UINT Quality{0};
};

struct D3D11_VIEWPORT
{
    float TopLeftX{};
    float TopLeftY{};
    float Width{};
    float Height{};
    float MinDepth{};
    float MaxDepth{1.0f};
};

struct D3D11_BUFFER_DESC
{
    UINT ByteWidth{};
    D3D11_USAGE Usage{D3D11_USAGE_DEFAULT};
    UINT BindFlags{};
    UINT CPUAccessFlags{};
    UINT MiscFlags{};
    UINT StructureByteStride{};
};

struct D3D11_SUBRESOURCE_DATA
{
    void const *pSysMem{};
    UINT SysMemPitch{};
    UINT SysMemSlicePitch{};
};

struct D3D11_MAPPED_SUBRESOURCE
{
    void *pData{};
    UINT RowPitch{};
    UINT DepthPitch{};
};

struct D3D11_TEXTURE2D_DESC
{
    UINT Width{};
    UINT Height{};
    UINT MipLevels{1};
    UINT ArraySize{1};
    DXGI_FORMAT Format{DXGI_FORMAT_UNKNOWN};
    DXGI_SAMPLE_DESC SampleDesc{};
    D3D11_USAGE Usage{D3D11_USAGE_DEFAULT};
    UINT BindFlags{};
    UINT CPUAccessFlags{};
    UINT MiscFlags{};
};

struct D3D11_SHADER_RESOURCE_VIEW_DESC
{
    DXGI_FORMAT Format{DXGI_FORMAT_UNKNOWN};
    D3D11_SRV_DIMENSION ViewDimension{D3D11_SRV_DIMENSION_UNKNOWN};
    union
    {
        struct
        {
            UINT FirstElement;
            UINT NumElements;
        } Buffer;
        struct
        {
            UINT MostDetailedMip;
            UINT MipLevels;
        } Texture2D;
        struct
        {
            UINT MostDetailedMip;
            UINT MipLevels;
            UINT FirstArraySlice;
            UINT ArraySize;
        } Texture2DArray;
        struct
        {
            UINT MostDetailedMip;
            UINT MipLevels;
            UINT First2DArrayFace;
            UINT NumCubes;
        } TextureCubeArray;
    };
};

struct D3D11_RENDER_TARGET_VIEW_DESC
{
    DXGI_FORMAT Format{DXGI_FORMAT_UNKNOWN};
    D3D11_RTV_DIMENSION ViewDimension{D3D11_RTV_DIMENSION_TEXTURE2D};
    struct
    {
        UINT MipSlice;
    } Texture2D;
};

struct D3D11_DEPTH_STENCIL_VIEW_DESC
{
    DXGI_FORMAT Format{DXGI_FORMAT_D32_FLOAT};
    D3D11_DSV_DIMENSION ViewDimension{D3D11_DSV_DIMENSION_TEXTURE2D};
    UINT Flags{};
    struct
    {
        UINT MipSlice;
    } Texture2D;
};

struct D3D11_RASTERIZER_DESC
{
    D3D11_FILL_MODE FillMode{D3D11_FILL_SOLID};
    D3D11_CULL_MODE CullMode{D3D11_CULL_NONE};
    BOOL FrontCounterClockwise{FALSE};
    INT DepthBias{};
    float DepthBiasClamp{};
    float SlopeScaledDepthBias{};
    BOOL DepthClipEnable{TRUE};
    BOOL ScissorEnable{FALSE};
    BOOL MultisampleEnable{FALSE};
    BOOL AntialiasedLineEnable{FALSE};
};

struct D3D11_DEPTH_STENCIL_DESC
{
    bool DepthEnable{true};
    D3D11_DEPTH_WRITE_MASK DepthWriteMask{D3D11_DEPTH_WRITE_MASK_ALL};
    D3D11_COMPARISON_FUNC DepthFunc{D3D11_COMPARISON_GREATER};
    BOOL StencilEnable{FALSE};
    UINT8 StencilReadMask{0xff};
    UINT8 StencilWriteMask{0xff};
};

struct D3D11_SAMPLER_DESC
{
    D3D11_FILTER Filter{D3D11_FILTER_ANISOTROPIC};
    D3D11_TEXTURE_ADDRESS_MODE AddressU{D3D11_TEXTURE_ADDRESS_WRAP};
    D3D11_TEXTURE_ADDRESS_MODE AddressV{D3D11_TEXTURE_ADDRESS_WRAP};
    D3D11_TEXTURE_ADDRESS_MODE AddressW{D3D11_TEXTURE_ADDRESS_WRAP};
    float MipLODBias{};
    UINT MaxAnisotropy{16};
    D3D11_COMPARISON_FUNC ComparisonFunc{D3D11_COMPARISON_ALWAYS};
    float BorderColor[4]{};
    float MinLOD{0.0f};
    float MaxLOD{D3D11_FLOAT32_MAX};
};

struct D3D11_INPUT_ELEMENT_DESC
{
    char const *SemanticName{};
    UINT SemanticIndex{};
    DXGI_FORMAT Format{DXGI_FORMAT_UNKNOWN};
    UINT InputSlot{};
    UINT AlignedByteOffset{};
    D3D11_INPUT_CLASSIFICATION InputSlotClass{D3D11_INPUT_PER_VERTEX_DATA};
    UINT InstanceDataStepRate{};
};

// Reference-counted base matching COM AddRef / Release lifecycle
struct ID3D11RefCounted
{
    virtual ~ID3D11RefCounted() = default;

    std::uint32_t AddRef() noexcept
    {
        return refCount.fetch_add(1u, std::memory_order_relaxed) + 1u;
    }

    std::uint32_t Release() noexcept
    {
        auto const prev = refCount.fetch_sub(1u, std::memory_order_acq_rel);
        if (prev == 1u)
        {
            delete this;
            return 0u;
        }
        return prev - 1u;
    }

private:
    std::atomic<std::uint32_t> refCount{1u};
};

struct ID3DBlob : ID3D11RefCounted
{
    std::vector<std::uint8_t> bytes;
    void *GetBufferPointer() noexcept { return bytes.data(); }
    std::size_t GetBufferSize() const noexcept { return bytes.size(); }
};

struct ID3D11Resource : ID3D11RefCounted {};

struct ID3D11Buffer final : ID3D11Resource
{
    D3D11_BUFFER_DESC desc{};
    std::uint32_t glBuffer{0};
    std::vector<std::uint8_t> cpuShadow;

    ~ID3D11Buffer() override;
};

struct ID3D11Texture2D final : ID3D11Resource
{
    D3D11_TEXTURE2D_DESC desc{};
    std::uint32_t glTexture{0};
    std::uint32_t glTarget{0};
    bool isDefaultBackbuffer{false};

    ~ID3D11Texture2D() override;
    void GetDesc(D3D11_TEXTURE2D_DESC *outDesc) const noexcept
    {
        if (outDesc != nullptr)
            *outDesc = desc;
    }
};

struct ID3D11ShaderResourceView final : ID3D11RefCounted
{
    std::uint32_t glTexture{0};
    std::uint32_t glTarget{0};
    bool ownsGlTexture{false};
    ID3D11Texture2D *textureRef{nullptr};
    ID3D11Buffer *bufferRef{nullptr};
    D3D11_SHADER_RESOURCE_VIEW_DESC desc{};

    ~ID3D11ShaderResourceView() override;
};

inline ImTextureID ToImTextureID(ID3D11ShaderResourceView const *srv) noexcept
{
    return (srv != nullptr) ? static_cast<ImTextureID>(srv->glTexture) : ImTextureID_Invalid;
}

struct ID3D11RenderTargetView final : ID3D11RefCounted
{
    ID3D11Texture2D *textureRef{nullptr};
    bool isDefaultBackbuffer{false};

    ~ID3D11RenderTargetView() override;
};

struct ID3D11DepthStencilView final : ID3D11RefCounted
{
    ID3D11Texture2D *textureRef{nullptr};
    bool isDefaultBackbuffer{false};

    ~ID3D11DepthStencilView() override;
};

struct ID3D11RasterizerState final : ID3D11RefCounted
{
    D3D11_RASTERIZER_DESC desc{};
};

struct ID3D11DepthStencilState final : ID3D11RefCounted
{
    D3D11_DEPTH_STENCIL_DESC desc{};
};

struct ID3D11SamplerState final : ID3D11RefCounted
{
    D3D11_SAMPLER_DESC desc{};
    std::uint32_t glSampler{0};

    ~ID3D11SamplerState() override;
};

struct ResolvedInputAttribute
{
    std::uint32_t location{0};
    DXGI_FORMAT format{DXGI_FORMAT_UNKNOWN};
    std::uint32_t offset{0};
};

struct ID3D11InputLayout final : ID3D11RefCounted
{
    std::vector<ResolvedInputAttribute> attributes;
};

struct ID3D11ShaderBase : ID3D11RefCounted
{
    std::uint32_t glShader{0};
    std::string debugName;

    ~ID3D11ShaderBase() override;
};

struct ID3D11VertexShader final : ID3D11ShaderBase {};
struct ID3D11PixelShader final : ID3D11ShaderBase {};
struct ID3D11GeometryShader final : ID3D11ShaderBase {};
struct ID3D11HullShader final : ID3D11ShaderBase {};
struct ID3D11DomainShader final : ID3D11ShaderBase {};
struct ID3D11ComputeShader final : ID3D11ShaderBase {};

struct IDXGIAdapter1 final : ID3D11RefCounted {};

struct IDXGISwapChain final : ID3D11RefCounted
{
    SDL_Window *window{nullptr};
    std::uint32_t width{1336};
    std::uint32_t height{768};

    HRESULT GetBuffer(UINT bufferIdx, ID3D11Texture2D **outBackBuffer);
    HRESULT ResizeBuffers(UINT bufferCount, UINT newWidth, UINT newHeight, DXGI_FORMAT newFormat, UINT flags);
    HRESULT Present(UINT syncInterval, UINT flags);
};

struct ID3D11Device final : ID3D11RefCounted
{
    bool hasGlContext{false};

    HRESULT CreateBuffer(D3D11_BUFFER_DESC const *desc, D3D11_SUBRESOURCE_DATA const *initialData, ID3D11Buffer **outBuffer);
    HRESULT CreateTexture2D(D3D11_TEXTURE2D_DESC const *desc, D3D11_SUBRESOURCE_DATA const *initialData, ID3D11Texture2D **outTexture);
    HRESULT CreateShaderResourceView(ID3D11Resource *resource, D3D11_SHADER_RESOURCE_VIEW_DESC const *desc, ID3D11ShaderResourceView **outSrv);
    HRESULT CreateRenderTargetView(ID3D11Texture2D *texture, D3D11_RENDER_TARGET_VIEW_DESC const *desc, ID3D11RenderTargetView **outRtv);
    HRESULT CreateDepthStencilView(ID3D11Texture2D *texture, D3D11_DEPTH_STENCIL_VIEW_DESC const *desc, ID3D11DepthStencilView **outDsv);
    HRESULT CreateRasterizerState(D3D11_RASTERIZER_DESC const *desc, ID3D11RasterizerState **outState);
    HRESULT CreateDepthStencilState(D3D11_DEPTH_STENCIL_DESC const *desc, ID3D11DepthStencilState **outState);
    HRESULT CreateSamplerState(D3D11_SAMPLER_DESC const *desc, ID3D11SamplerState **outState);
    HRESULT CreateInputLayout(D3D11_INPUT_ELEMENT_DESC const *elements, UINT numElements, void const *shaderBytecode, std::size_t bytecodeLength, ID3D11InputLayout **outLayout);

    HRESULT CreateGlslVertexShader(std::string const &name, char const *glslSrc, ID3D11VertexShader **outShader);
    HRESULT CreateGlslPixelShader(std::string const &name, char const *glslSrc, ID3D11PixelShader **outShader);

    // Stubs for unsupported raw DXBC game shaders (AMP disabled by default)
    HRESULT CreateVertexShader(void const *, std::size_t, void *, ID3D11VertexShader **outShader) { if (outShader) *outShader = nullptr; return E_NOTIMPL; }
    HRESULT CreatePixelShader(void const *, std::size_t, void *, ID3D11PixelShader **outShader) { if (outShader) *outShader = nullptr; return E_NOTIMPL; }
    HRESULT CreateGeometryShader(void const *, std::size_t, void *, ID3D11GeometryShader **outShader) { if (outShader) *outShader = nullptr; return E_NOTIMPL; }
    HRESULT CreateHullShader(void const *, std::size_t, void *, ID3D11HullShader **outShader) { if (outShader) *outShader = nullptr; return E_NOTIMPL; }
    HRESULT CreateDomainShader(void const *, std::size_t, void *, ID3D11DomainShader **outShader) { if (outShader) *outShader = nullptr; return E_NOTIMPL; }
    HRESULT CreateComputeShader(void const *, std::size_t, void *, ID3D11ComputeShader **outShader) { if (outShader) *outShader = nullptr; return E_NOTIMPL; }
};

struct ID3D11DeviceContext final : ID3D11RefCounted
{
    explicit ID3D11DeviceContext(bool hasGlContext_);
    ~ID3D11DeviceContext() override;

    HRESULT Map(ID3D11Buffer *buffer, UINT subresource, D3D11_MAP mapType, UINT mapFlags, D3D11_MAPPED_SUBRESOURCE *mapped);
    void Unmap(ID3D11Buffer *buffer, UINT subresource);

    void OMSetRenderTargets(UINT numViews, ID3D11RenderTargetView *const *rtvs, ID3D11DepthStencilView *dsv);
    void ClearRenderTargetView(ID3D11RenderTargetView *rtv, float const colorRGBA[4]);
    void ClearDepthStencilView(ID3D11DepthStencilView *dsv, UINT clearFlags, float depth, UINT8 stencil);

    void RSSetViewports(UINT numViewports, D3D11_VIEWPORT const *viewports);
    void RSSetState(ID3D11RasterizerState *state);
    void OMSetDepthStencilState(ID3D11DepthStencilState *state, UINT stencilRef);

    void IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY topology);
    void IASetInputLayout(ID3D11InputLayout *layout);
    void IASetVertexBuffers(UINT startSlot, UINT numBuffers, ID3D11Buffer *const *buffers, UINT const *strides, UINT const *offsets);
    void IASetIndexBuffer(ID3D11Buffer *buffer, DXGI_FORMAT format, UINT offset);

    void VSSetShader(ID3D11VertexShader *shader, void *const *, UINT);
    void PSSetShader(ID3D11PixelShader *shader, void *const *, UINT);

    void VSSetConstantBuffers(UINT startSlot, UINT numBuffers, ID3D11Buffer *const *buffers);
    void PSSetConstantBuffers(UINT startSlot, UINT numBuffers, ID3D11Buffer *const *buffers);

    void VSSetShaderResources(UINT startSlot, UINT numViews, ID3D11ShaderResourceView *const *srvs);
    void PSSetShaderResources(UINT startSlot, UINT numViews, ID3D11ShaderResourceView *const *srvs);
    void PSSetSamplers(UINT startSlot, UINT numSamplers, ID3D11SamplerState *const *samplers);

    void Draw(UINT vertexCount, UINT startVertexLocation);
    void DrawIndexed(UINT indexCount, UINT startIndexLocation, INT baseVertexLocation);

private:
    void PrepareDrawPipeline();
    std::uint32_t GetOrLinkProgram(std::uint32_t vsObj, std::uint32_t psObj);

    bool hasGlContext{false};
    std::uint32_t previewFbo{0};
    std::uint32_t sharedVao{0};
    std::uint32_t fallbackWhiteTex{0};
    bool offscreenActive{false};
    std::uint32_t currentOffscreenWidth{0};
    std::uint32_t currentOffscreenHeight{0};

    D3D_PRIMITIVE_TOPOLOGY currentTopology{D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST};
    ID3D11InputLayout *currentLayout{nullptr};
    ID3D11Buffer *currentVertexBuffer{nullptr};
    UINT currentVertexStride{0};
    UINT currentVertexOffset{0};
    ID3D11Buffer *currentIndexBuffer{nullptr};
    DXGI_FORMAT currentIndexFormat{DXGI_FORMAT_R16_UINT};
    UINT currentIndexOffset{0};

    ID3D11VertexShader *currentVS{nullptr};
    ID3D11PixelShader *currentPS{nullptr};

    struct ProgramKey
    {
        std::uint32_t vs{0};
        std::uint32_t ps{0};
        bool operator==(ProgramKey const &) const = default;
    };
    struct ProgramEntry
    {
        ProgramKey key{};
        std::uint32_t program{0};
    };
    std::vector<ProgramEntry> programCache;
};

// Uploads a RGBA8 / sRGB RGBA8 buffer directly into an OpenGL 2D texture + SRV
HRESULT CreateOpenGLSRVFromRGBA8(
    ID3D11Device *device,
    std::uint8_t const *rgbaPixels,
    std::size_t width,
    std::size_t height,
    bool isSrgb,
    ID3D11ShaderResourceView **outSrv);
