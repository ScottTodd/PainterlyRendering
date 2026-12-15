[shader("fragment")]
float4 fragmentMain(float3 color : COLOR0) : SV_Target0
{
    return float4(color, 1.0);
}
