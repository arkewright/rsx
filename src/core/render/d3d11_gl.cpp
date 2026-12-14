#include <pch.h>
#include <core/render/d3d11_gl.h>

#if !defined(BUILD_NOGUI)
#include <GL/gl.h>
#include <GL/glext.h>
#include <SDL3/SDL.h>
#endif

namespace
{
std::uint32_t SemanticToLocation(char const *semanticName, UINT semanticIndex) noexcept
{
    if (semanticName == nullptr)
        return 0u;
    if (::_stricmp(semanticName, "POSITION") == 0)
        return 0u;
    if (::_stricmp(semanticName, "NORMAL") == 0)
        return 1u;
    if (::_stricmp(semanticName, "COLOR") == 0)
        return 2u;
    if (::_stricmp(semanticName, "TEXCOORD") == 0)
        return (semanticIndex == 0u) ? 3u : 4u;
    if (::_stricmp(semanticName, "UNUSED") == 0 or ::_stricmp(semanticName, "UNK") == 0)
        return 5u;
    if (::_stricmp(semanticName, "BLENDWEIGHT") == 0)
        return 6u;
    if (::_stricmp(semanticName, "BLENDINDICES") == 0)
        return 7u;
    return 8u + semanticIndex;
}

std::uint32_t VertexFormatByteSize(DXGI_FORMAT fmt) noexcept
{
    switch (fmt)
    {
    case DXGI_FORMAT_R32_FLOAT:
    case DXGI_FORMAT_R32_UINT:
    case DXGI_FORMAT_R32_SINT:
    case DXGI_FORMAT_R8G8B8A8_UNORM:
    case DXGI_FORMAT_R8G8B8A8_UINT:
    case DXGI_FORMAT_R16G16_SINT:
    case DXGI_FORMAT_R16G16_UINT:
        return 4u;
    case DXGI_FORMAT_R32G32_FLOAT:
    case DXGI_FORMAT_R32G32_UINT:
    case DXGI_FORMAT_R16G16B16A16_SINT:
    case DXGI_FORMAT_R16G16B16A16_UINT:
        return 8u;
    case DXGI_FORMAT_R32G32B32_FLOAT:
    case DXGI_FORMAT_R32G32B32_UINT:
        return 12u;
    case DXGI_FORMAT_R32G32B32A32_FLOAT:
    case DXGI_FORMAT_R32G32B32A32_UINT:
        return 16u;
    default:
        return 4u;
    }
}

#if !defined(BUILD_NOGUI)
struct GlAttribSpec
{
    GLint components{4};
    GLenum type{GL_FLOAT};
    bool isInteger{false};
    GLboolean normalized{GL_FALSE};
};

GlAttribSpec ToGlAttribSpec(DXGI_FORMAT fmt) noexcept
{
    switch (fmt)
    {
    case DXGI_FORMAT_R32_FLOAT:
        return {1, GL_FLOAT, false, GL_FALSE};
    case DXGI_FORMAT_R32G32_FLOAT:
        return {2, GL_FLOAT, false, GL_FALSE};
    case DXGI_FORMAT_R32G32B32_FLOAT:
        return {3, GL_FLOAT, false, GL_FALSE};
    case DXGI_FORMAT_R32G32B32A32_FLOAT:
        return {4, GL_FLOAT, false, GL_FALSE};
    case DXGI_FORMAT_R8G8B8A8_UNORM:
        return {4, GL_UNSIGNED_BYTE, false, GL_TRUE};
    case DXGI_FORMAT_R8G8B8A8_UINT:
        return {4, GL_UNSIGNED_BYTE, true, GL_FALSE};
    case DXGI_FORMAT_R32_UINT:
        return {1, GL_UNSIGNED_INT, true, GL_FALSE};
    case DXGI_FORMAT_R32G32_UINT:
        return {2, GL_UNSIGNED_INT, true, GL_FALSE};
    case DXGI_FORMAT_R16G16_SINT:
        return {2, GL_SHORT, true, GL_FALSE};
    case DXGI_FORMAT_R16G16B16A16_SINT:
        return {4, GL_SHORT, true, GL_FALSE};
    case DXGI_FORMAT_R16G16_UINT:
        return {2, GL_UNSIGNED_SHORT, true, GL_FALSE};
    case DXGI_FORMAT_R16G16B16A16_UINT:
        return {4, GL_UNSIGNED_SHORT, true, GL_FALSE};
    default:
        return {4, GL_FLOAT, false, GL_FALSE};
    }
}

GLenum ToGlCompareFunc(D3D11_COMPARISON_FUNC fn) noexcept
{
    switch (fn)
    {
    case D3D11_COMPARISON_NEVER:         return GL_NEVER;
    case D3D11_COMPARISON_LESS:          return GL_LESS;
    case D3D11_COMPARISON_EQUAL:         return GL_EQUAL;
    case D3D11_COMPARISON_LESS_EQUAL:    return GL_LEQUAL;
    case D3D11_COMPARISON_GREATER:       return GL_GREATER;
    case D3D11_COMPARISON_NOT_EQUAL:     return GL_NOTEQUAL;
    case D3D11_COMPARISON_GREATER_EQUAL: return GL_GEQUAL;
    case D3D11_COMPARISON_ALWAYS:
    default:                             return GL_ALWAYS;
    }
}

GLenum ToGlWrapMode(D3D11_TEXTURE_ADDRESS_MODE mode) noexcept
{
    switch (mode)
    {
    case D3D11_TEXTURE_ADDRESS_WRAP:        return GL_REPEAT;
    case D3D11_TEXTURE_ADDRESS_MIRROR:      return GL_MIRRORED_REPEAT;
    case D3D11_TEXTURE_ADDRESS_CLAMP:       return GL_CLAMP_TO_EDGE;
    case D3D11_TEXTURE_ADDRESS_BORDER:      return GL_CLAMP_TO_BORDER;
    case D3D11_TEXTURE_ADDRESS_MIRROR_ONCE: return GL_MIRROR_CLAMP_TO_EDGE;
    default:                                return GL_REPEAT;
    }
}

GLenum ToGlTopology(D3D_PRIMITIVE_TOPOLOGY topo) noexcept
{
    switch (topo)
    {
    case D3D_PRIMITIVE_TOPOLOGY_POINTLIST:     return GL_POINTS;
    case D3D_PRIMITIVE_TOPOLOGY_LINELIST:      return GL_LINES;
    case D3D_PRIMITIVE_TOPOLOGY_LINESTRIP:     return GL_LINE_STRIP;
    case D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP: return GL_TRIANGLE_STRIP;
    case D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST:
    default:                                   return GL_TRIANGLES;
    }
}

struct GlTexFormatInfo
{
    GLenum internalFormat{GL_RGBA8};
    GLenum pixelFormat{GL_RGBA};
    GLenum pixelType{GL_UNSIGNED_BYTE};
    bool isDepth{false};
};

GlTexFormatInfo ToGlTexFormat(DXGI_FORMAT fmt, UINT bindFlags) noexcept
{
    if ((bindFlags & D3D11_BIND_DEPTH_STENCIL) != 0
        or fmt == DXGI_FORMAT_D32_FLOAT
        or fmt == DXGI_FORMAT_R32_TYPELESS)
    {
        return {GL_DEPTH_COMPONENT32F, GL_DEPTH_COMPONENT, GL_FLOAT, true};
    }
    switch (fmt)
    {
    case DXGI_FORMAT_R24G8_TYPELESS:
    case DXGI_FORMAT_R24_UNORM_X8_TYPELESS:
        return {GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, false};
    case DXGI_FORMAT_R16_TYPELESS:
    case DXGI_FORMAT_R16_UNORM:
        return {GL_R16, GL_RED, GL_UNSIGNED_SHORT, false};
    case DXGI_FORMAT_B8G8R8A8_UNORM:
    case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:
        return {GL_RGBA8, GL_BGRA, GL_UNSIGNED_BYTE, false};
    case DXGI_FORMAT_R8G8B8A8_UNORM:
    case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:
    default:
        return {GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, false};
    }
}

GLuint CompileGlShader(GLenum stage, std::string const &name, char const *src)
{
    GLuint const sh = glCreateShader(stage);
    glShaderSource(sh, 1, &src, nullptr);
    glCompileShader(sh);

    GLint ok = GL_FALSE;
    glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (ok != GL_TRUE)
    {
        GLint logLen = 0;
        glGetShaderiv(sh, GL_INFO_LOG_LENGTH, &logLen);
        std::string infoLog(static_cast<std::size_t>(std::max(logLen, 1)), '\0');
        glGetShaderInfoLog(sh, logLen, nullptr, infoLog.data());
        Log("** failed to compile OpenGL shader '%s':\n%s\n", name.c_str(), infoLog.c_str());
        glDeleteShader(sh);
        return 0u;
    }
    return sh;
}
#endif
} // namespace

ID3D11Buffer::~ID3D11Buffer()
{
#if !defined(BUILD_NOGUI)
    if (glBuffer != 0u)
    {
        GLuint const id = glBuffer;
        glDeleteBuffers(1, &id);
        glBuffer = 0u;
    }
#endif
}

ID3D11Texture2D::~ID3D11Texture2D()
{
#if !defined(BUILD_NOGUI)
    if (glTexture != 0u and not isDefaultBackbuffer)
    {
        GLuint const id = glTexture;
        glDeleteTextures(1, &id);
        glTexture = 0u;
    }
#endif
}

ID3D11ShaderResourceView::~ID3D11ShaderResourceView()
{
#if !defined(BUILD_NOGUI)
    if (ownsGlTexture and glTexture != 0u)
    {
        GLuint const id = glTexture;
        glDeleteTextures(1, &id);
        glTexture = 0u;
    }
#endif
    if (textureRef != nullptr)
    {
        textureRef->Release();
        textureRef = nullptr;
    }
    if (bufferRef != nullptr)
    {
        bufferRef->Release();
        bufferRef = nullptr;
    }
}

ID3D11RenderTargetView::~ID3D11RenderTargetView()
{
    if (textureRef != nullptr)
    {
        textureRef->Release();
        textureRef = nullptr;
    }
}

ID3D11DepthStencilView::~ID3D11DepthStencilView()
{
    if (textureRef != nullptr)
    {
        textureRef->Release();
        textureRef = nullptr;
    }
}

ID3D11SamplerState::~ID3D11SamplerState()
{
#if !defined(BUILD_NOGUI)
    if (glSampler != 0u)
    {
        GLuint const id = glSampler;
        glDeleteSamplers(1, &id);
        glSampler = 0u;
    }
#endif
}

ID3D11ShaderBase::~ID3D11ShaderBase()
{
#if !defined(BUILD_NOGUI)
    if (glShader != 0u)
    {
        glDeleteShader(glShader);
        glShader = 0u;
    }
#endif
}

HRESULT IDXGISwapChain::GetBuffer(UINT, ID3D11Texture2D **outBackBuffer)
{
    if (outBackBuffer == nullptr)
        return E_INVALIDARG;

    auto *tex = new ID3D11Texture2D();
    tex->isDefaultBackbuffer = true;
    tex->desc.Width = width;
    tex->desc.Height = height;
    tex->desc.MipLevels = 1;
    tex->desc.ArraySize = 1;
    tex->desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    tex->desc.BindFlags = D3D11_BIND_RENDER_TARGET;
    *outBackBuffer = tex;
    return S_OK;
}

HRESULT IDXGISwapChain::ResizeBuffers(UINT, UINT newWidth, UINT newHeight, DXGI_FORMAT, UINT)
{
    width = std::max(newWidth, 1u);
    height = std::max(newHeight, 1u);
    return S_OK;
}

HRESULT IDXGISwapChain::Present(UINT syncInterval, UINT)
{
#if !defined(BUILD_NOGUI)
    if (window != nullptr)
    {
        SDL_GL_SetSwapInterval(static_cast<int>(syncInterval));
        SDL_GL_SwapWindow(window);
    }
#else
    UNUSED(syncInterval);
#endif
    return S_OK;
}

HRESULT ID3D11Device::CreateBuffer(D3D11_BUFFER_DESC const *desc, D3D11_SUBRESOURCE_DATA const *initialData, ID3D11Buffer **outBuffer)
{
    if (desc == nullptr or outBuffer == nullptr)
        return E_INVALIDARG;

    auto *buf = new ID3D11Buffer();
    buf->desc = *desc;
    std::size_t const allocSize = std::max<std::size_t>(desc->ByteWidth, 16u);
    buf->cpuShadow.resize(allocSize, 0u);
    if (initialData != nullptr and initialData->pSysMem != nullptr and desc->ByteWidth > 0u)
    {
        std::memcpy(buf->cpuShadow.data(), initialData->pSysMem, desc->ByteWidth);
    }

#if !defined(BUILD_NOGUI)
    if (hasGlContext)
    {
        GLuint id = 0u;
        glCreateBuffers(1, &id);
        GLenum const usage = (desc->Usage == D3D11_USAGE_DYNAMIC) ? GL_DYNAMIC_DRAW : GL_STATIC_DRAW;
        glNamedBufferData(id, static_cast<GLsizeiptr>(allocSize), buf->cpuShadow.data(), usage);
        buf->glBuffer = id;
    }
#endif

    *outBuffer = buf;
    return S_OK;
}

HRESULT ID3D11Device::CreateTexture2D(D3D11_TEXTURE2D_DESC const *desc, D3D11_SUBRESOURCE_DATA const *initialData, ID3D11Texture2D **outTexture)
{
    if (desc == nullptr or outTexture == nullptr)
        return E_INVALIDARG;

    auto *tex = new ID3D11Texture2D();
    tex->desc = *desc;
    tex->desc.Width = std::max(tex->desc.Width, 1u);
    tex->desc.Height = std::max(tex->desc.Height, 1u);
    tex->desc.MipLevels = std::max(tex->desc.MipLevels, 1u);
    tex->desc.ArraySize = std::max(tex->desc.ArraySize, 1u);

#if !defined(BUILD_NOGUI)
    if (hasGlContext)
    {
        auto const fmtInfo = ToGlTexFormat(tex->desc.Format, tex->desc.BindFlags);
        bool const isCube = (tex->desc.MiscFlags & D3D11_RESOURCE_MISC_TEXTURECUBE) != 0u;
        bool const isArray = tex->desc.ArraySize > 1u;

        GLenum target = GL_TEXTURE_2D;
        if (isCube)
            target = (tex->desc.ArraySize > 6u) ? GL_TEXTURE_CUBE_MAP_ARRAY : GL_TEXTURE_CUBE_MAP;
        else if (isArray)
            target = GL_TEXTURE_2D_ARRAY;

        GLuint id = 0u;
        glCreateTextures(target, 1, &id);

        if (target == GL_TEXTURE_2D)
        {
            glTextureStorage2D(id, static_cast<GLsizei>(tex->desc.MipLevels), fmtInfo.internalFormat,
                static_cast<GLsizei>(tex->desc.Width), static_cast<GLsizei>(tex->desc.Height));
            if (initialData != nullptr and initialData[0].pSysMem != nullptr and not fmtInfo.isDepth)
            {
                glTextureSubImage2D(id, 0, 0, 0,
                    static_cast<GLsizei>(tex->desc.Width), static_cast<GLsizei>(tex->desc.Height),
                    fmtInfo.pixelFormat, fmtInfo.pixelType, initialData[0].pSysMem);
            }
        }
        else if (target == GL_TEXTURE_CUBE_MAP)
        {
            glTextureStorage2D(id, static_cast<GLsizei>(tex->desc.MipLevels), fmtInfo.internalFormat,
                static_cast<GLsizei>(tex->desc.Width), static_cast<GLsizei>(tex->desc.Height));
            if (initialData != nullptr and not fmtInfo.isDepth)
            {
                for (UINT face = 0; face < 6u and face < tex->desc.ArraySize; ++face)
                {
                    if (initialData[face].pSysMem != nullptr)
                    {
                        glTextureSubImage3D(id, 0, 0, 0, static_cast<GLint>(face),
                            static_cast<GLsizei>(tex->desc.Width), static_cast<GLsizei>(tex->desc.Height), 1,
                            fmtInfo.pixelFormat, fmtInfo.pixelType, initialData[face].pSysMem);
                    }
                }
            }
        }
        else
        {
            glTextureStorage3D(id, static_cast<GLsizei>(tex->desc.MipLevels), fmtInfo.internalFormat,
                static_cast<GLsizei>(tex->desc.Width), static_cast<GLsizei>(tex->desc.Height),
                static_cast<GLsizei>(tex->desc.ArraySize));
            if (initialData != nullptr and not fmtInfo.isDepth)
            {
                for (UINT slice = 0; slice < tex->desc.ArraySize; ++slice)
                {
                    if (initialData[slice].pSysMem != nullptr)
                    {
                        glTextureSubImage3D(id, 0, 0, 0, static_cast<GLint>(slice),
                            static_cast<GLsizei>(tex->desc.Width), static_cast<GLsizei>(tex->desc.Height), 1,
                            fmtInfo.pixelFormat, fmtInfo.pixelType, initialData[slice].pSysMem);
                    }
                }
            }
        }

        glTextureParameteri(id, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTextureParameteri(id, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTextureParameteri(id, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTextureParameteri(id, GL_TEXTURE_WRAP_T, GL_REPEAT);

        tex->glTexture = id;
        tex->glTarget = target;
    }
#endif

    *outTexture = tex;
    return S_OK;
}

HRESULT ID3D11Device::CreateShaderResourceView(ID3D11Resource *resource, D3D11_SHADER_RESOURCE_VIEW_DESC const *desc, ID3D11ShaderResourceView **outSrv)
{
    if (resource == nullptr or outSrv == nullptr)
        return E_INVALIDARG;

    auto *srv = new ID3D11ShaderResourceView();
    if (desc != nullptr)
        srv->desc = *desc;

    if (auto *tex = dynamic_cast<ID3D11Texture2D *>(resource))
    {
        tex->AddRef();
        srv->textureRef = tex;
        srv->glTexture = tex->glTexture;
        srv->glTarget = tex->glTarget;
    }
    else if (auto *buf = dynamic_cast<ID3D11Buffer *>(resource))
    {
        buf->AddRef();
        srv->bufferRef = buf;
    }

    *outSrv = srv;
    return S_OK;
}

HRESULT ID3D11Device::CreateRenderTargetView(ID3D11Texture2D *texture, D3D11_RENDER_TARGET_VIEW_DESC const *, ID3D11RenderTargetView **outRtv)
{
    if (texture == nullptr or outRtv == nullptr)
        return E_INVALIDARG;

    auto *rtv = new ID3D11RenderTargetView();
    texture->AddRef();
    rtv->textureRef = texture;
    rtv->isDefaultBackbuffer = texture->isDefaultBackbuffer;
    *outRtv = rtv;
    return S_OK;
}

HRESULT ID3D11Device::CreateDepthStencilView(ID3D11Texture2D *texture, D3D11_DEPTH_STENCIL_VIEW_DESC const *, ID3D11DepthStencilView **outDsv)
{
    if (texture == nullptr or outDsv == nullptr)
        return E_INVALIDARG;

    auto *dsv = new ID3D11DepthStencilView();
    texture->AddRef();
    dsv->textureRef = texture;
    dsv->isDefaultBackbuffer = texture->isDefaultBackbuffer;
    *outDsv = dsv;
    return S_OK;
}

HRESULT ID3D11Device::CreateRasterizerState(D3D11_RASTERIZER_DESC const *desc, ID3D11RasterizerState **outState)
{
    if (desc == nullptr or outState == nullptr)
        return E_INVALIDARG;
    auto *st = new ID3D11RasterizerState();
    st->desc = *desc;
    *outState = st;
    return S_OK;
}

HRESULT ID3D11Device::CreateDepthStencilState(D3D11_DEPTH_STENCIL_DESC const *desc, ID3D11DepthStencilState **outState)
{
    if (desc == nullptr or outState == nullptr)
        return E_INVALIDARG;
    auto *st = new ID3D11DepthStencilState();
    st->desc = *desc;
    *outState = st;
    return S_OK;
}

HRESULT ID3D11Device::CreateSamplerState(D3D11_SAMPLER_DESC const *desc, ID3D11SamplerState **outState)
{
    if (desc == nullptr or outState == nullptr)
        return E_INVALIDARG;

    auto *st = new ID3D11SamplerState();
    st->desc = *desc;
#if !defined(BUILD_NOGUI)
    if (hasGlContext)
    {
        GLuint id = 0u;
        glCreateSamplers(1, &id);
        glSamplerParameteri(id, GL_TEXTURE_WRAP_S, static_cast<GLint>(ToGlWrapMode(desc->AddressU)));
        glSamplerParameteri(id, GL_TEXTURE_WRAP_T, static_cast<GLint>(ToGlWrapMode(desc->AddressV)));
        glSamplerParameteri(id, GL_TEXTURE_WRAP_R, static_cast<GLint>(ToGlWrapMode(desc->AddressW)));
        if (desc->Filter == D3D11_FILTER_MIN_MAG_MIP_POINT)
        {
            glSamplerParameteri(id, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glSamplerParameteri(id, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        }
        else
        {
            glSamplerParameteri(id, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
            glSamplerParameteri(id, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        }
        if (desc->Filter == D3D11_FILTER_ANISOTROPIC and desc->MaxAnisotropy > 1u)
        {
            glSamplerParameterf(id, GL_TEXTURE_MAX_ANISOTROPY, static_cast<float>(desc->MaxAnisotropy));
        }
        st->glSampler = id;
    }
#endif
    *outState = st;
    return S_OK;
}

HRESULT ID3D11Device::CreateInputLayout(D3D11_INPUT_ELEMENT_DESC const *elements, UINT numElements, void const *, std::size_t, ID3D11InputLayout **outLayout)
{
    if (elements == nullptr or outLayout == nullptr)
        return E_INVALIDARG;

    auto *layout = new ID3D11InputLayout();
    layout->attributes.reserve(numElements);

    std::uint32_t runningOffset = 0u;
    for (UINT i = 0; i < numElements; ++i)
    {
        auto const &el = elements[i];
        std::uint32_t const offset = (el.AlignedByteOffset == D3D11_APPEND_ALIGNED_ELEMENT)
            ? runningOffset
            : el.AlignedByteOffset;
        layout->attributes.push_back(ResolvedInputAttribute{
            .location = SemanticToLocation(el.SemanticName, el.SemanticIndex),
            .format = el.Format,
            .offset = offset,
        });
        runningOffset = offset + VertexFormatByteSize(el.Format);
    }

    *outLayout = layout;
    return S_OK;
}

HRESULT ID3D11Device::CreateGlslVertexShader(std::string const &name, char const *glslSrc, ID3D11VertexShader **outShader)
{
    if (glslSrc == nullptr or outShader == nullptr)
        return E_INVALIDARG;

    auto *sh = new ID3D11VertexShader();
    sh->debugName = name;
#if !defined(BUILD_NOGUI)
    if (hasGlContext)
    {
        sh->glShader = CompileGlShader(GL_VERTEX_SHADER, name, glslSrc);
        if (sh->glShader == 0u)
        {
            sh->Release();
            *outShader = nullptr;
            return E_FAIL;
        }
    }
#endif
    *outShader = sh;
    return S_OK;
}

HRESULT ID3D11Device::CreateGlslPixelShader(std::string const &name, char const *glslSrc, ID3D11PixelShader **outShader)
{
    if (glslSrc == nullptr or outShader == nullptr)
        return E_INVALIDARG;

    auto *sh = new ID3D11PixelShader();
    sh->debugName = name;
#if !defined(BUILD_NOGUI)
    if (hasGlContext)
    {
        sh->glShader = CompileGlShader(GL_FRAGMENT_SHADER, name, glslSrc);
        if (sh->glShader == 0u)
        {
            sh->Release();
            *outShader = nullptr;
            return E_FAIL;
        }
    }
#endif
    *outShader = sh;
    return S_OK;
}

ID3D11DeviceContext::ID3D11DeviceContext(bool hasGlContext_) : hasGlContext(hasGlContext_)
{
#if !defined(BUILD_NOGUI)
    if (hasGlContext)
    {
        glCreateFramebuffers(1, &previewFbo);
        glCreateVertexArrays(1, &sharedVao);

        glCreateTextures(GL_TEXTURE_2D, 1, &fallbackWhiteTex);
        glTextureStorage2D(fallbackWhiteTex, 1, GL_RGBA8, 1, 1);
        std::uint32_t const whitePixel = 0xFFFFFFFFu;
        glTextureSubImage2D(fallbackWhiteTex, 0, 0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, &whitePixel);
        glTextureParameteri(fallbackWhiteTex, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTextureParameteri(fallbackWhiteTex, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    }
#endif
}

ID3D11DeviceContext::~ID3D11DeviceContext()
{
#if !defined(BUILD_NOGUI)
    if (hasGlContext)
    {
        for (auto const &entry : programCache)
        {
            if (entry.program != 0u)
                glDeleteProgram(entry.program);
        }
        if (fallbackWhiteTex != 0u)
            glDeleteTextures(1, &fallbackWhiteTex);
        if (sharedVao != 0u)
            glDeleteVertexArrays(1, &sharedVao);
        if (previewFbo != 0u)
            glDeleteFramebuffers(1, &previewFbo);
    }
#endif
}

HRESULT ID3D11DeviceContext::Map(ID3D11Buffer *buffer, UINT, D3D11_MAP, UINT, D3D11_MAPPED_SUBRESOURCE *mapped)
{
    if (buffer == nullptr or mapped == nullptr)
        return E_INVALIDARG;

    mapped->pData = buffer->cpuShadow.data();
    mapped->RowPitch = buffer->desc.ByteWidth;
    mapped->DepthPitch = buffer->desc.ByteWidth;
    return S_OK;
}

void ID3D11DeviceContext::Unmap(ID3D11Buffer *buffer, UINT)
{
#if !defined(BUILD_NOGUI)
    if (hasGlContext and buffer != nullptr and buffer->glBuffer != 0u)
    {
        glNamedBufferSubData(buffer->glBuffer, 0, static_cast<GLsizeiptr>(buffer->cpuShadow.size()), buffer->cpuShadow.data());
    }
#else
    UNUSED(buffer);
#endif
}

void ID3D11DeviceContext::OMSetRenderTargets(UINT numViews, ID3D11RenderTargetView *const *rtvs, ID3D11DepthStencilView *dsv)
{
#if !defined(BUILD_NOGUI)
    if (not hasGlContext)
        return;

    ID3D11RenderTargetView *rtv = (numViews > 0u and rtvs != nullptr) ? rtvs[0] : nullptr;
    if (rtv == nullptr or rtv->isDefaultBackbuffer or rtv->textureRef == nullptr)
    {
        glBindFramebuffer(GL_FRAMEBUFFER, 0u);
        glClipControl(GL_LOWER_LEFT, GL_NEGATIVE_ONE_TO_ONE);
        offscreenActive = false;
        return;
    }

    glNamedFramebufferTexture(previewFbo, GL_COLOR_ATTACHMENT0, rtv->textureRef->glTexture, 0);
    GLuint const depthTex = (dsv != nullptr and dsv->textureRef != nullptr and not dsv->isDefaultBackbuffer)
        ? dsv->textureRef->glTexture
        : 0u;
    glNamedFramebufferTexture(previewFbo, GL_DEPTH_ATTACHMENT, depthTex, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, previewFbo);

    // Match D3D11 top-left UV origin and [0, 1] Reversed-Z clip depth
    glClipControl(GL_UPPER_LEFT, GL_ZERO_TO_ONE);
    offscreenActive = true;
    currentOffscreenWidth = rtv->textureRef->desc.Width;
    currentOffscreenHeight = rtv->textureRef->desc.Height;
#else
    UNUSED(numViews);
    UNUSED(rtvs);
    UNUSED(dsv);
#endif
}

void ID3D11DeviceContext::ClearRenderTargetView(ID3D11RenderTargetView *rtv, float const colorRGBA[4])
{
#if !defined(BUILD_NOGUI)
    if (not hasGlContext or colorRGBA == nullptr)
        return;

    if (rtv != nullptr and not rtv->isDefaultBackbuffer and previewFbo != 0u)
    {
        glClearNamedFramebufferfv(previewFbo, GL_COLOR, 0, colorRGBA);
    }
    else
    {
        glDisable(GL_SCISSOR_TEST);
        glClearColor(colorRGBA[0], colorRGBA[1], colorRGBA[2], colorRGBA[3]);
        glClear(GL_COLOR_BUFFER_BIT);
    }
#else
    UNUSED(rtv);
    UNUSED(colorRGBA);
#endif
}

void ID3D11DeviceContext::ClearDepthStencilView(ID3D11DepthStencilView *dsv, UINT, float depth, UINT8)
{
#if !defined(BUILD_NOGUI)
    if (not hasGlContext)
        return;

    GLboolean prevDepthMask = GL_TRUE;
    glGetBooleanv(GL_DEPTH_WRITEMASK, &prevDepthMask);
    glDepthMask(GL_TRUE);

    if (dsv != nullptr and not dsv->isDefaultBackbuffer and previewFbo != 0u)
    {
        glClearNamedFramebufferfv(previewFbo, GL_DEPTH, 0, &depth);
    }
    else
    {
        glClearDepthf(depth);
        glClear(GL_DEPTH_BUFFER_BIT);
    }

    glDepthMask(prevDepthMask);
#else
    UNUSED(dsv);
    UNUSED(depth);
#endif
}

void ID3D11DeviceContext::RSSetViewports(UINT numViewports, D3D11_VIEWPORT const *viewports)
{
#if !defined(BUILD_NOGUI)
    if (not hasGlContext or numViewports == 0u or viewports == nullptr)
        return;

    auto const &vp = viewports[0];
    glViewport(
        static_cast<GLint>(vp.TopLeftX),
        static_cast<GLint>(vp.TopLeftY),
        std::max<GLsizei>(static_cast<GLsizei>(vp.Width), 1),
        std::max<GLsizei>(static_cast<GLsizei>(vp.Height), 1));
    glDepthRangef(vp.MinDepth, vp.MaxDepth);
#else
    UNUSED(numViewports);
    UNUSED(viewports);
#endif
}

void ID3D11DeviceContext::RSSetState(ID3D11RasterizerState *state)
{
#if !defined(BUILD_NOGUI)
    if (not hasGlContext or state == nullptr)
        return;

    glPolygonMode(GL_FRONT_AND_BACK, (state->desc.FillMode == D3D11_FILL_WIREFRAME) ? GL_LINE : GL_FILL);
    if (state->desc.CullMode == D3D11_CULL_NONE)
    {
        glDisable(GL_CULL_FACE);
    }
    else
    {
        glEnable(GL_CULL_FACE);
        glFrontFace(state->desc.FrontCounterClockwise ? GL_CCW : GL_CW);
        glCullFace((state->desc.CullMode == D3D11_CULL_FRONT) ? GL_FRONT : GL_BACK);
    }
#else
    UNUSED(state);
#endif
}

void ID3D11DeviceContext::OMSetDepthStencilState(ID3D11DepthStencilState *state, UINT)
{
#if !defined(BUILD_NOGUI)
    if (not hasGlContext or state == nullptr)
        return;

    if (state->desc.DepthEnable)
    {
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(ToGlCompareFunc(state->desc.DepthFunc));
        glDepthMask((state->desc.DepthWriteMask == D3D11_DEPTH_WRITE_MASK_ALL) ? GL_TRUE : GL_FALSE);
    }
    else
    {
        glDisable(GL_DEPTH_TEST);
        glDepthMask(GL_FALSE);
    }
#else
    UNUSED(state);
#endif
}

void ID3D11DeviceContext::IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY topology)
{
    currentTopology = topology;
}

void ID3D11DeviceContext::IASetInputLayout(ID3D11InputLayout *layout)
{
    currentLayout = layout;
}

void ID3D11DeviceContext::IASetVertexBuffers(UINT, UINT numBuffers, ID3D11Buffer *const *buffers, UINT const *strides, UINT const *offsets)
{
    if (numBuffers == 0u or buffers == nullptr)
    {
        currentVertexBuffer = nullptr;
        return;
    }
    currentVertexBuffer = buffers[0];
    currentVertexStride = (strides != nullptr) ? strides[0] : 0u;
    currentVertexOffset = (offsets != nullptr) ? offsets[0] : 0u;
}

void ID3D11DeviceContext::IASetIndexBuffer(ID3D11Buffer *buffer, DXGI_FORMAT format, UINT offset)
{
    currentIndexBuffer = buffer;
    currentIndexFormat = format;
    currentIndexOffset = offset;
}

void ID3D11DeviceContext::VSSetShader(ID3D11VertexShader *shader, void *const *, UINT)
{
    currentVS = shader;
}

void ID3D11DeviceContext::PSSetShader(ID3D11PixelShader *shader, void *const *, UINT)
{
    currentPS = shader;
}

void ID3D11DeviceContext::VSSetConstantBuffers(UINT startSlot, UINT numBuffers, ID3D11Buffer *const *buffers)
{
#if !defined(BUILD_NOGUI)
    if (not hasGlContext or buffers == nullptr)
        return;
    for (UINT i = 0; i < numBuffers; ++i)
    {
        GLuint const id = (buffers[i] != nullptr) ? buffers[i]->glBuffer : 0u;
        glBindBufferBase(GL_UNIFORM_BUFFER, startSlot + i, id);
    }
#else
    UNUSED(startSlot);
    UNUSED(numBuffers);
    UNUSED(buffers);
#endif
}

void ID3D11DeviceContext::PSSetConstantBuffers(UINT startSlot, UINT numBuffers, ID3D11Buffer *const *buffers)
{
    VSSetConstantBuffers(startSlot, numBuffers, buffers);
}

void ID3D11DeviceContext::VSSetShaderResources(UINT startSlot, UINT numViews, ID3D11ShaderResourceView *const *srvs)
{
#if !defined(BUILD_NOGUI)
    if (not hasGlContext or srvs == nullptr)
        return;
    for (UINT i = 0; i < numViews; ++i)
    {
        UINT const slot = startSlot + i;
        ID3D11ShaderResourceView *srv = srvs[i];
        if (srv != nullptr and srv->bufferRef != nullptr)
        {
            // Map high D3D11 StructuredBuffer slots (t60 -> binding 0, t61 -> binding 1, t62 -> binding 2)
            GLuint const ssboBinding = (slot >= 60u) ? (slot - 60u) : slot;
            if (ssboBinding < 16u)
                glBindBufferBase(GL_SHADER_STORAGE_BUFFER, ssboBinding, srv->bufferRef->glBuffer);
        }
    }
#else
    UNUSED(startSlot);
    UNUSED(numViews);
    UNUSED(srvs);
#endif
}

void ID3D11DeviceContext::PSSetShaderResources(UINT startSlot, UINT numViews, ID3D11ShaderResourceView *const *srvs)
{
#if !defined(BUILD_NOGUI)
    if (not hasGlContext or srvs == nullptr)
        return;
    for (UINT i = 0; i < numViews; ++i)
    {
        UINT const slot = startSlot + i;
        if (slot >= 16u)
            continue; // High AMP dummy texture slots (40..72) are unused in GLSL preview shaders
        ID3D11ShaderResourceView *srv = srvs[i];
        GLuint const texId = (srv != nullptr and srv->glTexture != 0u) ? srv->glTexture : fallbackWhiteTex;
        glBindTextureUnit(slot, texId);
    }
#else
    UNUSED(startSlot);
    UNUSED(numViews);
    UNUSED(srvs);
#endif
}

void ID3D11DeviceContext::PSSetSamplers(UINT startSlot, UINT numSamplers, ID3D11SamplerState *const *samplers)
{
#if !defined(BUILD_NOGUI)
    if (not hasGlContext or samplers == nullptr)
        return;
    for (UINT i = 0; i < numSamplers; ++i)
    {
        UINT const slot = startSlot + i;
        if (slot >= 16u)
            continue;
        GLuint const smpId = (samplers[i] != nullptr) ? samplers[i]->glSampler : 0u;
        glBindSampler(slot, smpId);
    }
#else
    UNUSED(startSlot);
    UNUSED(numSamplers);
    UNUSED(samplers);
#endif
}

std::uint32_t ID3D11DeviceContext::GetOrLinkProgram(std::uint32_t vsObj, std::uint32_t psObj)
{
#if !defined(BUILD_NOGUI)
    ProgramKey const key{.vs = vsObj, .ps = psObj};
    for (auto const &entry : programCache)
    {
        if (entry.key == key)
            return entry.program;
    }

    GLuint const prog = glCreateProgram();
    glAttachShader(prog, vsObj);
    glAttachShader(prog, psObj);
    glLinkProgram(prog);

    GLint ok = GL_FALSE;
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (ok != GL_TRUE)
    {
        GLint logLen = 0;
        glGetProgramiv(prog, GL_INFO_LOG_LENGTH, &logLen);
        std::string infoLog(static_cast<std::size_t>(std::max(logLen, 1)), '\0');
        glGetProgramInfoLog(prog, logLen, nullptr, infoLog.data());
        Log("** failed to link OpenGL shader program:\n%s\n", infoLog.c_str());
        glDeleteProgram(prog);
        return 0u;
    }

    glDetachShader(prog, vsObj);
    glDetachShader(prog, psObj);
    programCache.push_back(ProgramEntry{.key = key, .program = prog});
    return prog;
#else
    UNUSED(vsObj);
    UNUSED(psObj);
    return 0u;
#endif
}

void ID3D11DeviceContext::PrepareDrawPipeline()
{
#if !defined(BUILD_NOGUI)
    if (not hasGlContext or currentVS == nullptr or currentPS == nullptr or currentLayout == nullptr or currentVertexBuffer == nullptr)
        return;

    GLuint const prog = GetOrLinkProgram(currentVS->glShader, currentPS->glShader);
    if (prog == 0u)
        return;

    glUseProgram(prog);
    glBindVertexArray(sharedVao);
    glBindBuffer(GL_ARRAY_BUFFER, currentVertexBuffer->glBuffer);

    for (GLuint loc = 0; loc < 8u; ++loc)
    {
        glDisableVertexAttribArray(loc);
    }

    for (auto const &attr : currentLayout->attributes)
    {
        if (attr.location >= 16u)
            continue;
        auto const spec = ToGlAttribSpec(attr.format);
        glEnableVertexAttribArray(attr.location);
        auto const *bytePtr = reinterpret_cast<void const *>(static_cast<std::uintptr_t>(currentVertexOffset + attr.offset));
        if (spec.isInteger)
        {
            glVertexAttribIPointer(attr.location, spec.components, spec.type, static_cast<GLsizei>(currentVertexStride), bytePtr);
        }
        else
        {
            glVertexAttribPointer(attr.location, spec.components, spec.type, spec.normalized, static_cast<GLsizei>(currentVertexStride), bytePtr);
        }
    }

    if (currentIndexBuffer != nullptr)
    {
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, currentIndexBuffer->glBuffer);
    }
#endif
}

void ID3D11DeviceContext::Draw(UINT vertexCount, UINT startVertexLocation)
{
#if !defined(BUILD_NOGUI)
    if (not hasGlContext or vertexCount == 0u)
        return;
    PrepareDrawPipeline();
    glDrawArrays(ToGlTopology(currentTopology), static_cast<GLint>(startVertexLocation), static_cast<GLsizei>(vertexCount));
#else
    UNUSED(vertexCount);
    UNUSED(startVertexLocation);
#endif
}

void ID3D11DeviceContext::DrawIndexed(UINT indexCount, UINT startIndexLocation, INT baseVertexLocation)
{
#if !defined(BUILD_NOGUI)
    if (not hasGlContext or indexCount == 0u or currentIndexBuffer == nullptr)
        return;
    PrepareDrawPipeline();

    GLenum const idxType = (currentIndexFormat == DXGI_FORMAT_R32_UINT) ? GL_UNSIGNED_INT : GL_UNSIGNED_SHORT;
    std::size_t const idxElemBytes = (currentIndexFormat == DXGI_FORMAT_R32_UINT) ? 4u : 2u;
    auto const *idxOffsetPtr = reinterpret_cast<void const *>(static_cast<std::uintptr_t>(currentIndexOffset) + startIndexLocation * idxElemBytes);

    if (baseVertexLocation != 0)
    {
        glDrawElementsBaseVertex(ToGlTopology(currentTopology), static_cast<GLsizei>(indexCount), idxType, idxOffsetPtr, baseVertexLocation);
    }
    else
    {
        glDrawElements(ToGlTopology(currentTopology), static_cast<GLsizei>(indexCount), idxType, idxOffsetPtr);
    }
#else
    UNUSED(indexCount);
    UNUSED(startIndexLocation);
    UNUSED(baseVertexLocation);
#endif
}

HRESULT CreateOpenGLSRVFromRGBA8(
    ID3D11Device *device,
    std::uint8_t const *rgbaPixels,
    std::size_t width,
    std::size_t height,
    bool /*isSrgb*/,
    ID3D11ShaderResourceView **outSrv)
{
    if (device == nullptr or rgbaPixels == nullptr or outSrv == nullptr or width == 0u or height == 0u)
        return E_INVALIDARG;

#if !defined(BUILD_NOGUI)
    if (not device->hasGlContext)
        return E_FAIL;

    GLuint texId = 0u;
    glCreateTextures(GL_TEXTURE_2D, 1, &texId);
    if (texId == 0u)
        return E_FAIL;

    GLsizei const w = static_cast<GLsizei>(width);
    GLsizei const h = static_cast<GLsizei>(height);
    GLsizei const mipCount = 1 + static_cast<GLsizei>(std::bit_width(static_cast<std::uint32_t>(std::max(width, height))) - 1);

    glTextureStorage2D(texId, mipCount, GL_RGBA8, w, h);

    GLint prevUnpackAlign = 4;
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &prevUnpackAlign);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTextureSubImage2D(texId, 0, 0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, rgbaPixels);
    glPixelStorei(GL_UNPACK_ALIGNMENT, prevUnpackAlign);

    if (mipCount > 1)
        glGenerateTextureMipmap(texId);

    glTextureParameteri(texId, GL_TEXTURE_MIN_FILTER, (mipCount > 1) ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
    glTextureParameteri(texId, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTextureParameteri(texId, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTextureParameteri(texId, GL_TEXTURE_WRAP_T, GL_REPEAT);

    auto *srv = new ID3D11ShaderResourceView();
    srv->glTexture = texId;
    srv->glTarget = GL_TEXTURE_2D;
    srv->ownsGlTexture = true;
    *outSrv = srv;
    return S_OK;
#else
    UNUSED(device);
    UNUSED(rgbaPixels);
    UNUSED(width);
    UNUSED(height);
    UNUSED(outSrv);
    return E_FAIL;
#endif
}
