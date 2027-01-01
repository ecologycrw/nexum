// The pixel stage of a ground: the texture at the base mixed with the one on top, and then the light. The pixel is
// always opaque: the alpha of the textures is not read (specs/0010-chao-em-3d/plan.md, "O chão no Engine/Render").
// The filter of the textures and how they repeat belong to the sampler, which the draw chooses.
//
// The resources follow the layout that SDL GPU asks of a pixel stage: the textures and their samplers in space 2.
// After a change, run the target nexum_render_shaders and commit the .inc files with it
// (docs/adr/0048-shaders-compilados-no-windows.md).

#include "Ground.hlsli"

// Every texture of the ground, one in each layer, all of the same size.
Texture2DArray<float4> Textures : register(t0, space2);
SamplerState Sampler : register(s0, space2);

float4 main(GroundVaryings input) : SV_Target0
{
    const float3 base = Textures.Sample(Sampler, float3(input.BaseCoord, input.Textures.x)).rgb;
    const float3 top = Textures.Sample(Sampler, float3(input.TopCoord, input.Textures.y)).rgb;
    return float4(lerp(base, top, input.LightAndTop.a) * input.LightAndTop.rgb, 1.0);
}
