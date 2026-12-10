// What the vertex stage of a model (Model.vert.hlsl) gives to its pixel stage (Model.frag.hlsl). Both stages
// include this file, so the two sides of the interface cannot differ.
struct ModelVaryings
{
    float2 TexCoord : TEXCOORD0;
    // The light of the vertex in rgb and its alpha in a: the pixel stage multiplies the texture by it.
    float4 Color : TEXCOORD1;
    float4 Position : SV_Position;
};
