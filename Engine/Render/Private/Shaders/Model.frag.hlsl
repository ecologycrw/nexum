// The pixel stage of a model: the texture times the color of the vertex, in the alpha too, and then the cut
// (specs/0004-visualizador/plan.md, "A luz e os materiais"). The filter of the texture and how it repeats belong to
// the sampler, which the draw chooses.
//
// The resources follow the layout that SDL GPU asks of a pixel stage: the textures and their samplers in space 2
// and the uniform buffers in space 3. After a change, run the target nexum_render_shaders and commit the .inc files
// with it (docs/adr/0048-shaders-compilados-no-windows.md).

#include "Model.hlsli"

Texture2D<float4> Texture : register(t0, space2);
SamplerState Sampler : register(s0, space2);

cbuffer CutConstants : register(b0, space3)
{
    // A pixel whose alpha is at most x disappears; with x below 0, none does.
    float4 Cut;
};

float4 main(ModelVaryings input) : SV_Target0
{
    const float4 color = Texture.Sample(Sampler, input.TexCoord) * input.Color;
    if (color.a <= Cut.x)
    {
        discard;
    }
    return color;
}
