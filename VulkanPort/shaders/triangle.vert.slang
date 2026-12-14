struct VertexOutput
{
    float4 position : SV_Position;
    float3 color : COLOR0;
};

[shader("vertex")]
VertexOutput vertexMain(uint vertexID : SV_VertexID)
{
    const float2 positions[3] =
    {
        float2(0.0, -0.65),
        float2(0.65, 0.55),
        float2(-0.65, 0.55)
    };
    const float3 colors[3] =
    {
        float3(1.0, 0.25, 0.18),
        float3(0.25, 0.85, 0.35),
        float3(0.25, 0.45, 1.0)
    };

    VertexOutput output;
    output.position = float4(positions[vertexID], 0.0, 1.0);
    output.color = colors[vertexID];
    return output;
}
