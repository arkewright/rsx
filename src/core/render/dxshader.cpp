#include <pch.h>
#include <core/render/dx.h>
#include <core/render/dxshader.h>

extern CDXParentHandler* g_dxHandler;

namespace
{
// Exact GLSL 450 equivalents of all RSX HLSL preview shaders.
// With glClipControl(GL_UPPER_LEFT, GL_ZERO_TO_ONE) active on the preview FBO
// and XMMatrixTranspose uploaded into std140 mat4 blocks, `vec4 * mat4` in GLSL
// produces bit-identical clip-space coordinates to D3D11 `mul(float4, float4x4)`.

constexpr char kGlslPrimVS[] = R"(#version 450 core
layout(location = 0) in vec3 in_position;
layout(location = 2) in uvec4 in_color;

layout(std140, binding = 0) uniform VS_TransformConstants
{
    mat4 modelMatrix;
    mat4 viewMatrix;
    mat4 projectionMatrix;
};

layout(location = 0) out vec4 v_color;

void main()
{
    vec4 pos = vec4(in_position, 1.0) * modelMatrix;
    pos = pos * viewMatrix;
    pos = pos * projectionMatrix;
    gl_Position = pos;
    v_color = vec4(in_color) / 255.0;
}
)";

constexpr char kGlslPrimPS[] = R"(#version 450 core
layout(location = 0) in vec4 v_color;
layout(location = 0) out vec4 out_color;

void main()
{
    out_color = v_color;
}
)";

constexpr char kGlslModelVS[] = R"(#version 450 core
layout(location = 0) in vec3 in_position;
layout(location = 1) in uint in_normal;
layout(location = 2) in uvec4 in_color;
layout(location = 3) in vec2 in_uv;

layout(std140, binding = 0) uniform VS_TransformConstants
{
    mat4 modelMatrix;
    mat4 viewMatrix;
    mat4 projectionMatrix;
};

layout(location = 0) out vec3 v_worldPos;
layout(location = 1) out vec4 v_color;
layout(location = 2) out vec3 v_normal;
layout(location = 3) out vec2 v_uv;

vec3 unpackRTechNormal(uint packedNormal)
{
    bool signBit = ((packedNormal >> 28u) & 1u) != 0u;
    float val1 = signBit ? -255.0 : 255.0;
    float val2 = float((packedNormal >> 19u) & 0x1FFu) - 256.0;
    float val3 = float((packedNormal >> 10u) & 0x1FFu) - 256.0;
    uint idx1 = (packedNormal >> 29u) & 3u;
    uint idx2 = (0x124u >> (2u * idx1 + 2u)) & 3u;
    uint idx3 = (0x124u >> (2u * idx1 + 4u)) & 3u;
    float invLen = inversesqrt((255.0 * 255.0) + (val2 * val2) + (val3 * val3));
    float vals[4] = float[4](val1 * invLen, val2 * invLen, val3 * invLen, 0.0);
    if (idx1 == 0u)
        return vec3(vals[idx1], vals[idx2], vals[idx3]);
    else if (idx1 == 1u)
        return vec3(vals[idx3], vals[idx1], vals[idx2]);
    else
        return vec3(vals[idx2], vals[idx3], vals[idx1]);
}

void main()
{
    vec3 pos = vec3(-in_position.x, in_position.y, in_position.z);
    vec4 worldPos = vec4(pos, 1.0) * modelMatrix;
    vec4 clipPos = (worldPos * viewMatrix) * projectionMatrix;
    gl_Position = clipPos;
    v_worldPos = worldPos.xyz;
    v_color = vec4(in_color) / 255.0;
    vec3 nml = unpackRTechNormal(in_normal);
    v_normal = normalize((vec4(nml, 0.0) * modelMatrix).xyz);
    v_uv = in_uv;
}
)";

constexpr char kGlslModelPS[] = R"(#version 450 core
layout(location = 0) in vec3 v_worldPos;
layout(location = 1) in vec4 v_color;
layout(location = 2) in vec3 v_normal;
layout(location = 3) in vec2 v_uv;

layout(binding = 0) uniform sampler2D baseTexture;
layout(location = 0) out vec4 out_color;

void main()
{
    out_color = texture(baseTexture, v_uv);
}
)";

constexpr char kGlslBspPS[] = R"(#version 450 core
layout(location = 0) in vec3 v_worldPos;
layout(location = 1) in vec4 v_color;
layout(location = 2) in vec3 v_normal;
layout(location = 3) in vec2 v_uv;

layout(binding = 0) uniform sampler2D baseTexture;
layout(location = 0) out vec4 out_color;

void main()
{
    vec4 col = texture(baseTexture, v_uv);
    vec3 lightDir = normalize(vec3(0.4, 1.0, 0.3));
    float Id = 0.35 + (0.65 * clamp(dot(normalize(v_normal), lightDir), 0.0, 1.0));
    out_color = vec4(Id * col.rgb, 1.0);
}
)";

constexpr char kGlslVertexLitBumpVS[] = R"(#version 450 core
layout(location = 0) in vec3 in_position;
layout(location = 1) in vec3 in_normal;
layout(location = 2) in uint in_color;
layout(location = 3) in vec2 in_uv;
layout(location = 4) in vec2 in_lmapUV;
layout(location = 5) in uint in_unk;

layout(std140, binding = 0) uniform VS_TransformConstants
{
    mat4 modelMatrix;
    mat4 viewMatrix;
    mat4 projectionMatrix;
};

layout(location = 0) out vec3 v_worldPos;
layout(location = 1) out vec4 v_color;
layout(location = 2) out vec3 v_normal;
layout(location = 3) out vec2 v_uv;

void main()
{
    vec3 pos = in_position.xzy;
    vec4 worldPos = vec4(pos, 1.0) * modelMatrix;
    gl_Position = (worldPos * viewMatrix) * projectionMatrix;
    v_worldPos = worldPos.xyz;
    v_color = vec4(
        float(in_color & 0xffu) / 255.0,
        float((in_color >> 8u) & 0xffu) / 255.0,
        float((in_color >> 16u) & 0xffu) / 255.0,
        float((in_color >> 24u) & 0xffu) / 255.0);
    v_normal = normalize((vec4(in_normal.xzy, 0.0) * modelMatrix).xyz);
    v_uv = in_uv;
}
)";

constexpr char kGlslVertexLitFlatVS[] = R"(#version 450 core
layout(location = 0) in vec3 in_position;
layout(location = 1) in vec3 in_normal;
layout(location = 3) in vec2 in_uv;
layout(location = 5) in uint in_unk;

layout(std140, binding = 0) uniform VS_TransformConstants
{
    mat4 modelMatrix;
    mat4 viewMatrix;
    mat4 projectionMatrix;
};

layout(location = 0) out vec3 v_worldPos;
layout(location = 1) out vec4 v_color;
layout(location = 2) out vec3 v_normal;
layout(location = 3) out vec2 v_uv;

void main()
{
    vec3 pos = in_position.xzy;
    vec4 worldPos = vec4(pos, 1.0) * modelMatrix;
    gl_Position = (worldPos * viewMatrix) * projectionMatrix;
    v_worldPos = worldPos.xyz;
    v_color = vec4(0.5, 0.5, 1.0, 1.0);
    v_normal = normalize((vec4(in_normal.xzy, 0.0) * modelMatrix).xyz);
    v_uv = in_uv;
}
)";

constexpr char kGlslVertexUnlitTSVS[] = R"(#version 450 core
layout(location = 0) in vec3 in_position;
layout(location = 1) in vec3 in_normal;
layout(location = 3) in vec2 in_uv;
layout(location = 5) in uvec2 in_unk;

layout(std140, binding = 0) uniform VS_TransformConstants
{
    mat4 modelMatrix;
    mat4 viewMatrix;
    mat4 projectionMatrix;
};

layout(location = 0) out vec3 v_worldPos;
layout(location = 1) out vec4 v_color;
layout(location = 2) out vec3 v_normal;
layout(location = 3) out vec2 v_uv;

void main()
{
    vec3 pos = in_position.xzy;
    vec4 worldPos = vec4(pos, 1.0) * modelMatrix;
    gl_Position = (worldPos * viewMatrix) * projectionMatrix;
    v_worldPos = worldPos.xyz;
    v_color = vec4(0.5, 0.5, 0.5, 1.0);
    v_normal = normalize((vec4(in_normal.xzy, 0.0) * modelMatrix).xyz);
    v_uv = in_uv;
}
)";

char const *ResolveGlslSource(std::string const &path, eShaderType type) noexcept
{
    if (path.ends_with("prim_vs"))
        return kGlslPrimVS;
    if (path.ends_with("prim_ps"))
        return kGlslPrimPS;
    if (path.ends_with("model_vs") or path.ends_with("amp_vs"))
        return kGlslModelVS;
    if (path.ends_with("model_ps"))
        return kGlslModelPS;
    if (path.ends_with("bsp_ps"))
        return kGlslBspPS;
    if (path.ends_with("vertexLitBump_vs"))
        return kGlslVertexLitBumpVS;
    if (path.ends_with("vertexLitFlat_vs"))
        return kGlslVertexLitFlatVS;
    if (path.ends_with("vertexUnlitTS_vs"))
        return kGlslVertexUnlitTSVS;
    return (type == eShaderType::Vertex) ? kGlslModelVS : kGlslModelPS;
}
} // namespace

CShader* CDXShaderManager::GetShaderByPath(const std::string& path)
{
	if (m_shaders.contains(path))
		return m_shaders.at(path);

	return nullptr;
}

CShader* CDXShaderManager::LoadShaderFromString(const std::string& path, const std::string& sourceString, eShaderType type, D3D11_INPUT_ELEMENT_DESC* inputLayoutDesc, UINT numInputElements)
{
	UNUSED(sourceString);

	if (CShader* existing = GetShaderByPath(path))
		return existing;

	Log("* loading %s shader %s from string\n", GetShaderTypeName(type), path.c_str());

	char const *glslSrc = ResolveGlslSource(path, type);
	ID3D11Device* const device = g_dxHandler->GetDevice();
	if (!device)
		return nullptr;

	CShader* const shader = new CShader();
	shader->m_name = path;
	shader->m_type = type;
	shader->m_bytecodeBlob = nullptr;

	HRESULT hr = E_FAIL;
	switch (type)
	{
	case eShaderType::Pixel:
		hr = device->CreateGlslPixelShader(path, glslSrc, reinterpret_cast<ID3D11PixelShader**>(&shader->m_dxShader));
		break;
	case eShaderType::Vertex:
		hr = device->CreateGlslVertexShader(path, glslSrc, reinterpret_cast<ID3D11VertexShader**>(&shader->m_dxShader));
		break;
	default:
		delete shader;
		return nullptr;
	}

	if (FAILED(hr))
	{
		Log("** failed to create %s shader '%s'. HRESULT = 0x%08x\n", GetShaderTypeName(type), path.c_str(), hr);
		delete shader;
		return nullptr;
	}

	if (type == eShaderType::Vertex && !shader->m_inputLayout)
	{
		if (!inputLayoutDesc)
		{
			inputLayoutDesc = s_DefaultInputLayoutDesc;
			numInputElements = static_cast<UINT>(std::size(s_DefaultInputLayoutDesc));
		}

		hr = device->CreateInputLayout(
			inputLayoutDesc, numInputElements,
			nullptr, 0u,
			&shader->m_inputLayout
		);

		if (FAILED(hr))
		{
			delete shader;
			return nullptr;
		}
	}
	else
	{
		shader->m_inputLayout = nullptr;
	}

	m_shaders.emplace(path, shader);
	return shader;
}

CShader* CDXShaderManager::LoadShader(const std::string& path, eShaderType type, D3D11_INPUT_ELEMENT_DESC* inputLayoutDesc, UINT numInputElements)
{
	return LoadShaderFromString(path, {}, type, inputLayoutDesc, numInputElements);
}
