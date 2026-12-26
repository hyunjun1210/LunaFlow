cbuffer Scene : register(b0)
{
    row_major float4x4 ViewProjection;
    row_major float4x4 Skin[256];
    row_major float4x4 Normal[256];
    float4 BaseColor;
    float4 Options;
    float4 Eye;
};
Texture2D Diffuse : register(t0);
SamplerState LinearWrap : register(s0);
struct Input {
    float3 position : POSITION;
    float3 normal : NORMAL;
    float2 uv : TEXCOORD0;
    uint4 joints : BLENDINDICES;
    float4 weights : BLENDWEIGHT;
    float4 color : COLOR0;
};
struct Output {
    float4 position : SV_POSITION;
    float3 normal : NORMAL;
    float2 uv : TEXCOORD0;
    float4 color : COLOR0;
    float3 view : TEXCOORD1;
    float weight : TEXCOORD2;
    float3 rest : TEXCOORD3;
};
Output VSMain(Input input)
{
    float4 position = 0;
    float3 normal = 0;
    float influence = 0;
    [unroll] for (int i = 0; i < 4; ++i) {
        position += mul(float4(input.position,1),Skin[input.joints[i]]) * input.weights[i];
        normal += mul(float4(input.normal,0),Normal[input.joints[i]]).xyz * input.weights[i];
        if (Options.w == input.joints[i] + 1) influence += input.weights[i];
    }
    Output result;
    result.position = mul(position,ViewProjection);
    result.normal = normal;
    result.uv = input.uv;
    result.color = input.color;
    result.view = Eye.xyz - position.xyz * Eye.w;
    result.weight = saturate(influence);
    result.rest = input.position;
    return result;
}
float4 PSMain(Output input) : SV_TARGET
{
    float4 color = BaseColor * input.color;
    if (Options.x > .5) color *= Diffuse.Sample(LinearWrap,input.uv);
    if (Options.z == 1) {
        float2 offset = input.uv * 2 - 1;
        float fade = saturate(1 - dot(offset,offset));
        color.a *= fade * fade;
    }
    if (Options.y > .5) return color;
    if (color.a < .1) discard;
    float3 n = normalize(input.normal);
    if (!all(isfinite(n))) n = float3(0,1,0);
    float3 v = normalize(input.view);
    float3 lamp = normalize(float3(-.52,.85,-.67));
    float light = saturate((dot(n,lamp)+.38)/1.38);
    float fill = saturate(dot(n,normalize(float3(.8,.12,-.7))));
    float rim = pow(1-saturate(abs(dot(n,v))),3) * saturate(.45+.55*n.y);
    if (Options.w != 0) {
        // Continuous joint weights, including meshes with no such palette entry.
        float w = input.weight;
        float3 heat = lerp(float3(.405,.445,.495),float3(.16,.72,.79),saturate(w*2.5));
        heat = lerp(heat,float3(.99,.83,.30),saturate((w-.4)*3));
        heat = lerp(heat,float3(1,.36,.20),saturate((w-.735)/.265));
        return float4(heat*(.63+.37*light)+rim*.13,1);
    }
    if (Options.z == 2) {
        // Paint in each eye's bind-local space so the gaze follows the head.
        float2 uv = (input.rest.xy-BaseColor.xy)/BaseColor.z;
        uv.x -= sign(uv.x)*.177;
        float2 iris = uv/float2(.065,.075);
        float r = length(iris);
        float edge = max(fwidth(r),.02);
        float3 sclera = float3(1,.965,.93) * (.83+.17*saturate(.4-iris.y));
        float3 ring = float3(.12,.08,.11);
        float3 pigment = lerp(float3(.33,.17,.125),float3(.98,.61,.24),saturate(.13-iris.y));
        pigment = lerp(ring,pigment,smoothstep(.4,.53,r)*(1-smoothstep(.8,1,r)));
        float3 eyeColor = lerp(pigment,sclera,smoothstep(1-edge,1+edge,r));
        float glint = 1-smoothstep(.155,.225+edge,length(iris-float2(-.30,.22)));
        glint += .75*(1-smoothstep(.035,.1+edge,length(iris-float2(.43,-.34))));
        return float4(lerp(eyeColor,1,saturate(glint)),1);
    }
    float3 lit = color.rgb * (.46+.12*n.y+.45*light+.13*fill);
    float shine = saturate(dot(n,normalize(lamp+v)));
    float3 gloss = .034*pow(shine,24);
    return float4(lit + gloss + float3(.19,.22,.25)*rim,1);
}
