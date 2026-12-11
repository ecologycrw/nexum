// The vertex stage of a model. Each vertex is moved by the bone of its position, its normal is turned by the bone of
// its normal, and the light of the vertex comes from that normal. The numbers of the light come from the game, so
// the engine only follows the formula (specs/0004-visualizador/plan.md, "A luz e os materiais").
//
// The resources follow the layout that SDL GPU asks of a vertex stage: the storage buffers in space 0, after the
// textures (there are none), and the uniform buffers in space 1. After a change, run the target
// nexum_render_shaders and commit the .inc files with it (docs/adr/0048-shaders-compilados-no-windows.md).

#include "Model.hlsli"

// One bone of the palette: the three rows of a 3 x 4 matrix that takes a point of the space of the bone to the
// world. The placement of the model in the world is already in it.
struct PaletteBone
{
    float4 Row0;
    float4 Row1;
    float4 Row2;
};

// The bones of every model of the frame, 48 bytes each; each draw says where its own start.
StructuredBuffer<PaletteBone> Palette : register(t0, space0);

// The same for every draw of the frame.
cbuffer FrameConstants : register(b0, space1)
{
    // From the world to the clip space, column by column in memory, as the math of the core keeps it.
    float4x4 ViewProjection;
    // The direction of the light in xyz, fixed in the world and not normalized: turning the camera does not change
    // the light.
    float4 LightDirection;
    // The factor of the direction: x * (N . L) + y, never below z and with no limit above.
    float4 LightFactor;
};

// Each draw.
cbuffer DrawConstants : register(b1, space1)
{
    // The light of the object in rgb, cut to [0, 1] before anything else, and the alpha of the vertex in a.
    float4 ObjectLight;
    // Where the bones of this draw start in the palette.
    uint FirstBone;
    // 1 when the factor of the direction applies; with 0, the light is the light of the object alone.
    uint UsesLightFactor;
};

// The vertex as the model keeps it, 36 bytes.
struct VertexInput
{
    // In the space of the bone of the position.
    float3 Position : TEXCOORD0;
    // In the space of the bone of the normal, which may be another bone.
    float3 Normal : TEXCOORD1;
    float2 TexCoord : TEXCOORD2;
    // x: the bone of the position; y: the bone of the normal.
    uint2 Bones : TEXCOORD3;
};

float3 Transform(PaletteBone bone, float4 value)
{
    return float3(dot(bone.Row0, value), dot(bone.Row1, value), dot(bone.Row2, value));
}

ModelVaryings main(VertexInput input)
{
    const float3 position = Transform(Palette[FirstBone + input.Bones.x], float4(input.Position, 1.0));
    // A direction: its bone turns it and does not move it, and it is not normalized.
    const float3 normal = Transform(Palette[FirstBone + input.Bones.y], float4(input.Normal, 0.0));

    float3 light = saturate(ObjectLight.rgb);
    if (UsesLightFactor != 0)
    {
        const float factor = max(LightFactor.x * dot(normal, LightDirection.xyz) + LightFactor.y, LightFactor.z);
        light = saturate(light * factor);
    }

    ModelVaryings output;
    output.TexCoord = input.TexCoord;
    output.Color = float4(light, ObjectLight.a);
    output.Position = mul(ViewProjection, float4(position, 1.0));
    return output;
}
