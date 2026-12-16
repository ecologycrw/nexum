// The pixel stage of the overlay: the texel times the color of the vertex, in the alpha too
// (Nexum/Render/OverlayList.hpp). The filter of the texture, the clip rectangle and the mixing with what the target
// has belong to the draw (specs/0005-imgui/plan.md, "A lista 2D do Engine/Render").
//
// The resources follow the layout that SDL GPU asks of a pixel stage: the textures and their samplers in space 2.
// After a change, run the target nexum_render_shaders and commit the .inc files with it
// (docs/adr/0048-shaders-compilados-no-windows.md).

#include "Overlay.hlsli"

Texture2D<float4> Texture : register(t0, space2);
SamplerState Sampler : register(s0, space2);

float4 main(OverlayVaryings input) : SV_Target0
{
    return Texture.Sample(Sampler, input.TexCoord) * input.Color;
}
