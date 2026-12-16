// The vertex stage of the overlay, the 2D list drawn over the scene (Nexum/Render/OverlayList.hpp). The position of
// each vertex is in pixels of the target, x to the right and y down from its top-left corner, and becomes the space
// of the GPU by the size of the target (specs/0005-imgui/plan.md, "A lista 2D do Engine/Render"). The texture
// coordinate and the color pass on as they are.
//
// The resources follow the layout that SDL GPU asks of a vertex stage: the uniform buffers in space 1. After a
// change, run the target nexum_render_shaders and commit the .inc files with it
// (docs/adr/0048-shaders-compilados-no-windows.md).

#include "Overlay.hlsli"

// The same for every command of the list.
cbuffer TargetConstants : register(b0, space1)
{
    // The width and the height of the target, in pixels.
    float2 TargetSize;
};

// The vertex of the list, 20 bytes.
struct VertexInput
{
    float2 Position : TEXCOORD0;
    float2 TexCoord : TEXCOORD1;
    // The four bytes of the color, read as numbers from 0 to 1.
    float4 Color : TEXCOORD2;
};

OverlayVaryings main(VertexInput input)
{
    // From 0 to the size of the target, to -1 to 1. The space of the GPU has y up, so the top row of the target
    // is y = 1 there (SDL GPU takes care of the backends where it is the other way).
    const float2 place = input.Position / TargetSize * 2.0 - 1.0;

    OverlayVaryings output;
    output.TexCoord = input.TexCoord;
    output.Color = input.Color;
    output.Position = float4(place.x, -place.y, 0.0, 1.0);
    return output;
}
