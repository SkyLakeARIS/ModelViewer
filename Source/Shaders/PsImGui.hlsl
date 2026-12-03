// MEMO: ImGui 기본 프래그먼트 셰이더(imgui_impl_vulkan.cpp, glsl_shader.frag) 대체용.
// 바인딩·입력 location은 ImGui 기본 버텍스 셰이더와 디스크립터 레이아웃에 맞춘다.
[[vk::binding(0, 0)]]
Texture2D txImGui;

[[vk::binding(0, 1)]]
SamplerState texSampler;

struct PsInput
{
    [[vk::location(0)]] float4 Color : COLOR0;
    [[vk::location(1)]] float2 TexCoord : TEXCOORD0;
};

// MEMO: ImGui 정점 색·텍스처는 R8G8B8A8_UNORM이라 sRGB 값이 그대로 들어온다.
// SRGB 스왑체인이 출력 시 다시 인코딩하므로 선형으로 바꿔서 출력한다.
float3 SrgbToLinear(float3 srgb)
{
    const float3 linearLow = srgb / 12.92;
    const float3 linearHigh = pow((srgb + 0.055) / 1.055, 2.4);
    return lerp(linearHigh, linearLow, step(srgb, 0.04045));
}

float4 main(PsInput psInput) : SV_TARGET
{
    const float4 color = psInput.Color * txImGui.Sample(texSampler, psInput.TexCoord);
    return float4(SrgbToLinear(color.rgb), color.a);
}
