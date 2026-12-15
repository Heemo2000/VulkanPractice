#version 460

#extension GL_EXT_nonuniform_qualifier : require
#extension GL_EXT_buffer_reference : require
#extension GL_EXT_scalar_block_layout : require
#extension GL_EXT_shader_explicit_arithmetic_types_int64 : require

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


struct Material
{
    vec4 BaseColor;
    float Roughness;
    uint ColorTextureIndex;
    uint MetallicRoughnessTextureIndex;
};

layout(buffer_reference, scalar) readonly buffer MaterialPtr
{
    Material Materials[];
};

struct Light
{
    uint Type;
    vec3 Position;
    vec3 Color;
    vec3 Direction;
    float Intensity;
    float IntensityFactor;
    float Range;
    float InnerConeAngle;
    float OuterConeAngle;
};

layout(buffer_reference, scalar) readonly buffer LightsPtr
{
    Light Lights[];
};

struct ShadeInfo
{
    vec3 SurfaceColor;
    vec4 TexColor;
    float Shinyness;
    float SpecularStrength;
    vec3 Normal;
    vec3 ViewDir;
    vec3 LightDir;
};

layout(location = 0) in vec3 inFragW;
layout(location = 1) in vec3 inColor;
layout(location = 2) in vec3 inNormal;
layout(location = 3) in vec2 inUV;
layout(location = 4) in flat uint inMaterialIndex;
layout(location = 0) out vec4 fragColor;

layout(set = 0, binding = 0) uniform sampler2D textures[];


float attenuate(float lightDistance, float range)
{
    float inverseSquare = 1.0 / max(pow(lightDistance, 2.0), 0.0001);
    float window = pow(1.0 - pow(clamp(lightDistance / range, 0.0, 1.0), 4), 2);
    float attenuation = inverseSquare * window;
    return attenuation;
}

float specular(ShadeInfo shadeInfo)
{
    vec3 halfwayDir = normalize(shadeInfo.LightDir + shadeInfo.ViewDir);
    float NdotH = max(dot(shadeInfo.Normal, halfwayDir), 0);
    float m = mix(2.0, 128.0, shadeInfo.Shinyness);
    float spec = pow(NdotH, m);
    return spec;
}

void lightFragment(Light light, inout vec3 litFragment,
                   ShadeInfo shadeInfo, float attenuation)
{
    float d = max(dot(shadeInfo.Normal, shadeInfo.LightDir), 0);
    float intensity = light.Intensity * light.IntensityFactor / 683;
    vec3 radiance = light.Color * attenuation * intensity;
    vec3 diffuse = shadeInfo.SurfaceColor * radiance * d;
    float specularFactor = specular(shadeInfo);

    vec3 specularColor = specularFactor * radiance * shadeInfo.SpecularStrength;

    litFragment += diffuse + specularColor;
}


void main()
{
    
    MaterialPtr matBuff = MaterialPtr(frameConstants.MaterialBufferAddress);
    Material material = matBuff.Materials[inMaterialIndex];

    ShadeInfo shadeInfo;
    shadeInfo.TexColor = texture(textures[material.ColorTextureIndex], inUV);
    shadeInfo.SurfaceColor = inColor * shadeInfo.TexColor.rgb * material.BaseColor.rgb;
    shadeInfo.Normal = normalize(inNormal);
    shadeInfo.ViewDir = normalize(frameConstants.CamPosition - inFragW);

    vec3 ormColor = texture(textures[material.MetallicRoughnessTextureIndex], inUV).rgb;
    float roughness = material.Roughness * ormColor.g;

    shadeInfo.Shinyness = 1.0 - roughness;
    shadeInfo.SpecularStrength = pow(shadeInfo.Shinyness, 2.0) * 2.0;

    vec3 litColor = vec3(0);
    LightsPtr lightsBuff = LightsPtr(frameConstants.LightsBufferAddress);

    uint lightIndex = 0;
    for (uint i = 0; i < frameConstants.NumDirLights; i++)
    {
        Light light = lightsBuff.Lights[lightIndex + i];
        shadeInfo.LightDir = -light.Direction;
        lightFragment(light, litColor, shadeInfo, 1.0);
    }

    lightIndex += frameConstants.NumDirLights;

    for(uint i = 0; i < frameConstants.NumPointLights; i++)
    {
        Light light = lightsBuff.Lights[lightIndex + i];
        vec3 Length = light.Position - inFragW;
        float lightDistance = length(Length);
        
        Length = Length / lightDistance;
        shadeInfo.LightDir = Length;

        float attenuation = attenuate(lightDistance, light.Range);
        lightFragment(light, litColor, shadeInfo, attenuation);
    }

    lightIndex += frameConstants.NumPointLights;

    for (uint i = 0; i < frameConstants.NumSpotLights; i++)
    {
        Light light = lightsBuff.Lights[lightIndex + i];
        vec3 Length = light.Position - inFragW;
        float lightDistance = length(Length);
         
        Length = Length / lightDistance;
        shadeInfo.LightDir = Length;

        float attenuation = attenuate(lightDistance, light.Range);
        float cosS = dot(-Length, light.Direction);
        float cosU = cos(light.OuterConeAngle);
        float cosP = cos(light.InnerConeAngle);

        float t = clamp((cosS - cosU) / (cosP - cosU), 0, 1);
        float cone = smoothstep(0.0, 1.0, t);
        lightFragment(light, litColor, shadeInfo, attenuation * cone);
    }

    lightIndex += frameConstants.NumSpotLights;

    litColor += vec3(0.01) * shadeInfo.SurfaceColor;

    float exposure = 0.4;
    vec3 c = litColor * exposure;
    //vec3 tonemapped = c / (1.0 + c); //Reinhard
    vec3 tonemapped = clamp((c * (2.51 * c + 0.03)) / (c * (2.43 * c + 0.59) + 0.14), 0.0, 1.0);//ACES Filmic
    fragColor = vec4(tonemapped, shadeInfo.TexColor.a);
}