Shader "Hidden/LunaFlow/Contact"
{
    SubShader
    {
        Tags { "Queue"="Transparent-10" "RenderType"="Transparent" }
        Blend SrcAlpha OneMinusSrcAlpha
        Cull Off ZWrite Off
        Pass
        {
            CGPROGRAM
            #pragma vertex vert
            #pragma fragment frag
            #include "UnityCG.cginc"
            struct v2f { float4 pos:SV_POSITION; float2 uv:TEXCOORD0; };
            v2f vert (appdata_base v){v2f o;o.pos=UnityObjectToClipPos(v.vertex);o.uv=v.texcoord.xy;return o;}
            float4 frag (v2f i):SV_Target{
                float2 q=(i.uv-.5)*2;
                return float4(.01,.035,.065,.63*pow(saturate(1.-dot(q,q)),2.2));
            }
            ENDCG
        }
    }
}
