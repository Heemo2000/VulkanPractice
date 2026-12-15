#version 460

#extension GL_EXT_buffer_reference : require
#extension GL_EXT_scalar_block_layout : require
#extension GL_EXT_shader_explicit_arithmetic_types : require

layout(push_constant, scalar) uniform ParticleSystemFrameConstants
{
    uint64_t VertexBufferAddress;
    uint64_t RenderItemBufferAddress;
    uint64_t MaterialBufferAddress;
    uint64_t LightsBufferAddress;
    vec3 CamPosition;
    uint NumDirLights;
    uint NumPointLights;
    uint NumSpotLights;
} frameConstants;

struct Vertex
{
    vec3 Position;
    vec3 Color;
    vec3 Normal;
    vec2 UV;
};

layout(buffer_reference, scalar) readonly buffer VertexPtr
{
    Vertex Vertices[];
};

struct RenderItem
{
    mat4x4 WVP;
    mat4x4 WorldMatrix;
    uint MaterialIndex;
};

layout(buffer_reference, scalar) readonly buffer RenderItemPtr
{
    RenderItem RenderItems[];
};

layout(location = 0) out vec3 outFragW;
layout(location = 1) out vec3 outColor;
layout(location = 2) out vec3 outNormal;
layout(location = 3) out vec2 outUV;
layout(location = 4) out flat uint outMaterialIndex;

void main()
{
    VertexPtr vBuffer = VertexPtr(frameConstants.VertexBufferAddress);
    Vertex v = vBuffer.Vertices[gl_VertexIndex];

    RenderItemPtr riBuffer = RenderItemPtr(frameConstants.RenderItemBufferAddress);
    RenderItem ri = riBuffer.RenderItems[gl_InstanceIndex];

    outMaterialIndex = ri.MaterialIndex;

    gl_Position = ri.WVP * vec4(v.Position, 1.0);
    outFragW = (ri.WorldMatrix * vec4(v.Position, 1.0)).xyz;
    outColor = v.Color;
    outNormal = mat3x3(transpose(inverse(ri.WorldMatrix))) * v.Normal;
    outUV = v.UV;
    
}