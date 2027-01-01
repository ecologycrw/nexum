// The vertex stage of a ground (Nexum/Render/GroundStore.hpp). The vertices are already in the world. The light of
// each one is the color of its corner of the light grid, which stays in a buffer of its own, so that another light
// changes only that buffer (specs/0010-chao-em-3d/plan.md, "O chão no Engine/Render").
//
// The resources follow the layout that SDL GPU asks of a vertex stage: the storage buffers in space 0, after the
// textures (there are none), and the uniform buffers in space 1. After a change, run the target
// nexum_render_shaders and commit the .inc files with it (docs/adr/0048-shaders-compilados-no-windows.md).

#include "Ground.hlsli"

// The color of each corner of the light grid, row by row: 4 bytes each, red, green, blue and an alpha that is not read.
// It is already cut to what a screen shows, so what spreads over the triangles is the cut color.
ByteAddressBuffer Light : register(t0, space0);

// The same for every part of the ground. A number alone takes 4 bytes, right after the one before it.
cbuffer GroundConstants : register(b0, space1)
{
    // From the world to the clip space, column by column in memory, as the math of the core keeps it.
    float4x4 ViewProjection;
    // How many corners a row of the light grid has.
    uint LightColumns;
    // How far the textures that move are (Nexum/Render/SceneList.hpp, GroundMovement): along U, in whole images; the
    // most that the wave takes them along V, in whole images; and the place of the column 0 in the wave and how much
    // farther each column is, in whole turns.
    float Drift;
    float WaveHeight;
    float WavePhase;
    float WavePhasePerColumn;
};

// The bits of who moves.
static const uint kBaseMoves = 1;
static const uint kTopMoves = 2;

static const float kWholeTurn = 6.28318530718;

// The vertex as the store keeps it, 36 bytes.
struct VertexInput
{
    float3 Position : TEXCOORD0;
    float2 BaseCoord : TEXCOORD1;
    float2 TopCoord : TEXCOORD2;
    // The column and the row of the corner in the light grid.
    uint2 Corner : TEXCOORD3;
    // x: the number of the texture at the base; y: that of the one on top; z: how much of the one on top is seen, from
    // 0 to 255; w: which of the two move.
    uint4 Numbers : TEXCOORD4;
};

float3 LightAt(uint2 corner)
{
    const uint color = Light.Load((corner.y * LightColumns + corner.x) * 4);
    return float3(color & 0xFF, (color >> 8) & 0xFF, (color >> 16) & 0xFF) / 255.0;
}

// How far a texture that moves is at a corner of this column. A GPU only has to give a good sine from half a turn
// before 0 to half a turn after it, so the whole turns leave first.
float2 MovementAt(uint column)
{
    const float turns = WavePhase + WavePhasePerColumn * column;
    return float2(Drift, WaveHeight * sin((turns - floor(turns + 0.5)) * kWholeTurn));
}

GroundVaryings main(VertexInput input)
{
    GroundVaryings output;
    const float2 movement = MovementAt(input.Corner.x);
    output.BaseCoord = input.BaseCoord + ((input.Numbers.w & kBaseMoves) != 0 ? movement : 0.0);
    output.TopCoord = input.TopCoord + ((input.Numbers.w & kTopMoves) != 0 ? movement : 0.0);
    output.LightAndTop = float4(LightAt(input.Corner), input.Numbers.z / 255.0);
    output.Textures = input.Numbers.xy;
    output.Position = mul(ViewProjection, float4(input.Position, 1.0));
    return output;
}
