struct VertexToPixel
{
    float4 position : SV_POSITION;
    float2 uv : TEXTCOORD0;
};

Texture2D Pixels : register(t0);
SamplerState ClampSampler : register(s0);

float4 main(VertexToPixel input) : SV_TARGET
{
    float3 output;
    
    output.r = Pixels.Sample(ClampSampler, input.uv + float2(0.03, 0.03)).r;
    output.g = Pixels.Sample(ClampSampler, input.uv - float2(0.03, 0.03)).g;
    output.b = Pixels.Sample(ClampSampler, input.uv + float2(0, 0.05)).b;
    
	return float4(output, 1.0f);
}