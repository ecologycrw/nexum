// What the vertex stage of the overlay (Overlay.vert.hlsl) gives to its pixel stage (Overlay.frag.hlsl). Both stages
// include this file, so the two sides of the interface cannot differ.
struct OverlayVaryings
{
    float2 TexCoord : TEXCOORD0;
    // The color of the vertex, alpha included: the pixel stage multiplies the texel by it.
    float4 Color : TEXCOORD1;
    float4 Position : SV_Position;
};
