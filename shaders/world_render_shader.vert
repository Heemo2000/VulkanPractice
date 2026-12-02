#version 460

#extension GL_EXT_buffer_reference : require
#extension GL_EXT_scalar_block_layout : require
#extension GL_EXT_shader_explicit_arithmetic_types : require

layout(push_constant, scalar) uniform FrameConstants
{
    uint64_t VertexBufferAddress;
    uint64_t MaterialBufferAddress;
    uint64_t RenderItemBufferAddress;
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
    Vertex vertices[];
};

struct Material
{
    vec4 BaseColor;
    uint ColorTextureIndex;
};

layout(buffer_reference, scalar) readonly buffer MaterialPtr
{
    Material materials[];
};

struct RenderItem
{
    mat4x4 WVP;
    mat4x4 WorldMatrix;
    uint MaterialIndex;
};

layout(buffer_reference, scalar) readonly buffer RenderItemPtr
{
    RenderItem renderItems[];
};

layout(location = 0) out vec3 outColor;
layout(location = 1) out vec3 outNormal;
layout(location = 2) out vec2 outUV;
layout(location = 3) out flat uint outTextureIndex;
layout(location = 4) out flat vec4 outMaterialBaseColor;

void main()
{
    VertexPtr vBuffer = VertexPtr(frameConstants.VertexBufferAddress);
    Vertex v = vBuffer.vertices[gl_VertexIndex];

    RenderItemPtr riBuffer = RenderItemPtr(frameConstants.RenderItemBufferAddress);
    RenderItem ri = riBuffer.renderItems[gl_InstanceIndex];

    MaterialPtr matBuf = MaterialPtr(frameConstants.MaterialBufferAddress);
    Material material = matBuf.materials[ri.MaterialIndex];

    gl_Position = ri.WVP * vec4(v.Position, 1.0);
    outColor = v.Color;
    outNormal = mat3x3(transpose(inverse(ri.WorldMatrix))) * v.Normal;
    outUV = v.UV;
    outTextureIndex = material.ColorTextureIndex;
    outMaterialBaseColor = material.BaseColor;
}