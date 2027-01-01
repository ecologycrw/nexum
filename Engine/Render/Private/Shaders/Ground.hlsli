// What the vertex stage of a ground (Ground.vert.hlsl) gives to its pixel stage (Ground.frag.hlsl). Both stages
// include this file, so the two sides of the interface cannot differ.
struct GroundVaryings
{
    float2 BaseCoord : TEXCOORD0;
    float2 TopCoord : TEXCOORD1;
    // The light of the corner in rgb, and in a how much of the texture on top covers the one at the base.
    float4 LightAndTop : TEXCOORD2;
    // The numbers of the two textures in the stack, the base in x and the top in y: those of the first corner of the
    // cell, the same over both of its triangles.
    nointerpolation uint2 Textures : TEXCOORD3;
    float4 Position : SV_Position;
};
