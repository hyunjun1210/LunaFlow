Shader "Hidden/LunaFlow/LaunchSky"
{
    SubShader
    {
        Tags { "Queue"="Background" "RenderType"="Background" }
        Cull Off ZWrite Off
        Pass
        {
            CGPROGRAM
            #pragma vertex vert
            #pragma fragment frag
            #include "UnityCG.cginc"
            struct v2f { float4 pos:SV_POSITION; float2 uv:TEXCOORD0; };
            v2f vert (appdata_base v) {
                v2f o;
                o.pos=UnityObjectToClipPos(v.vertex);
                o.uv=v.texcoord.xy;return o;
            }
            float hash(float2 p){
                float3 p3=frac(float3(p.xyx)*.1031);p3+=dot(p3,p3.yzx+33.33);
                return frac((p3.x+p3.y)*p3.z);
            }
            float noise(float2 p){
                float2 i=floor(p),f=frac(p);
                f=f*f*(3.-2.*f);
                return lerp(lerp(hash(i),hash(i+float2(1,0)),f.x),
                        lerp(hash(i+float2(0,1)),hash(i+1),f.x),f.y);
            }
            float4 frag (v2f i):SV_Target {
                float2 uv=i.uv;
                float2 p=(uv-.5)*float2(1.77778,1);
                float haze=.055*noise(p*2.+54.)+.035*noise(p*4.+17.)+.015*noise(p*9.+100.);
                float sky=pow(1.-saturate(uv.y-.14-haze),2.3);
                float3 c=lerp(float3(.031,.079,.147),float3(.07,.37,.48),sky);
                c+=float3(.07,.21,.23)*exp(-dot(p+float2(.1,.1),p+float2(.1,.1))*6);
                float2 cell=floor(p*84),offset=frac(p*84)-.5;
                float sparkle=hash(cell);
                c+=smoothstep(.945,1.,sparkle)*exp(-dot(offset,offset)*220)*.53;
                c+=smoothstep(.992,1.,sparkle)*exp(-dot(offset,offset)*10)*.14;
                // Low sun over the tangent of a distant planet.
                float2 q=p-float2(-.57,-1.29);
                float d=length(q)-1.225;
                float sunset=exp(-pow((p.x+.62)*2.25,2));
                float3 light=lerp(float3(.30,.81,.95),float3(1,.64,.31),sunset);
                c+=light*(.65*exp(-abs(d)*45)+.20*exp(-abs(d)*7));
                float edge=min(0.,d);
                float3 planet=lerp(float3(.023,.064,.134),float3(.08,.199,.281),exp(edge*12));
                planet+=haze*float3(.35,.4,.55);
                planet+=light*(.65*exp(edge*49)+.27*exp(edge*13));
                c=lerp(planet,c,smoothstep(-.001,.001,d));
                c+=light*.45*exp(-abs(d)*550);
                float2 moon=p-float2(.494,.217);
                float r=length(moon);
                float surf=1.-smoothstep(.076,.078,r);
                float3 satellite=lerp(float3(.067,.155,.220),float3(.14,.33,.393),saturate(r/.078));
                float s=smoothstep(.076,.078,length(moon-float2(.017,.016)));
                satellite=lerp(satellite,float3(.86,.904,.843)*(1-haze),s);
                c=lerp(c,satellite,surf);
                c+=float3(.12,.37,.45)*.23*exp(-abs(r-.077)*50);
                c+=(hash(floor(uv*float2(1920,1080)))-.5)/255.;
                #ifndef UNITY_COLORSPACE_GAMMA
                    c=GammaToLinearSpace(c);
                #endif
                return float4(saturate(c),1);
            }
            ENDCG
        }
    }
}
