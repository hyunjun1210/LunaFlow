using System;
using System.IO;
using System.Linq;
using UnityEditor;
using UnityEditor.SceneManagement;
using UnityEngine;
using UnityEngine.Rendering;
using LunaFlow.UnityImporter;

public static class CourierStage
{
    private static Material Finish(string hex, float gloss=.23f, bool glow=false)
    {
        var mat=new Material(Shader.Find(glow?"Unlit/Color":"Standard"));
        if(!ColorUtility.TryParseHtmlString("#"+hex,out var tint))throw new Exception(hex);
        mat.color=tint;
        if(!glow)mat.SetFloat("_Glossiness",gloss);
        return mat;
    }
    private static Transform Part(PrimitiveType type, Material mat, Vector3 center, Vector3 size)
    {
        var obj=GameObject.CreatePrimitive(type);
        obj.transform.position=center;obj.transform.localScale=size;
        var renderer=obj.GetComponent<Renderer>();
        renderer.sharedMaterial=mat;renderer.shadowCastingMode=ShadowCastingMode.Off;
        return obj.transform;
    }
    private static void Sun(Vector3 origin,Color color,float strength,bool shadows)
    {
        var l=new GameObject("Stage light").AddComponent<Light>();
        l.type=LightType.Directional;l.transform.position=origin;l.transform.LookAt(Vector3.zero);
        l.color=color;l.intensity=strength;
        if(shadows){
            l.shadows=LightShadows.Soft;l.shadowStrength=.47f;l.shadowBias=.024f;l.shadowNormalBias=.22f;
            l.shadowResolution=LightShadowResolution.VeryHigh;
        }
    }
    private static void Stage()
    {
        QualitySettings.shadows=ShadowQuality.All;
        QualitySettings.shadowDistance=18;QualitySettings.shadowCascades=2;QualitySettings.pixelLightCount=6;
        RenderSettings.ambientMode=AmbientMode.Flat;
        RenderSettings.ambientLight=new Color(.18f,.195f,.233f);
        RenderSettings.fog=false;RenderSettings.reflectionIntensity=.33f;
        Sun(new Vector3(-4.5f,7,-4.9f),new Color(1,.916f,.81f),.89f,true);
        Sun(new Vector3(2f,1.2f,-4.5f),new Color(.62f,.82f,1),.279f,false);
        Sun(new Vector3(2.1f,3,4f),new Color(.59f,.93f,1),.85f,false);
        var rim=Finish("1a3243",.34f);var ice=Finish("4ce6d5",0,true);
        var pad=Finish("36495a",.18f);var steel=Finish("263446");var paint=Finish("c0d7d4");
        var orange=Finish("ffb452",0,true);
        void Disc(float r,float y,Material mat,float height=.036f) {
            Part(PrimitiveType.Cylinder,mat,new Vector3(0,y-height*.5f,0),new Vector3(2*r,.5f*height,2*r));
        }
        Disc(2.31f,-.121f,rim,.27f);Disc(2.29f,-.093f,ice);
        Disc(2.31f,-.044f,rim,.063f);Disc(2.19f,-.036f,steel);
        Disc(1.947f,-.027f,ice);Disc(1.918f,-.021f,rim);
        Disc(1.839f,-.016f,steel);Disc(1.512f,-.013f,rim);
        Disc(1.499f,-.011f,pad);
        Disc(1.09f,-.009f,steel);Disc(1.075f,-.006f,pad);
        Disc(.846f,-.004f,steel);Disc(.82f,-.002f,pad);
        for(int i=0;i<96;++i){
            var a=Quaternion.Euler(0,360f*i/96,0);
            bool major=i%8==0;
            Part(PrimitiveType.Cube,major?orange:paint,a*new Vector3(0,-.0346f,2.062f),
                new Vector3(major?.062f:.015f,.003f,major?.18f:.055f)).rotation=a;
            if(major){
                Part(PrimitiveType.Cube,rim,a*new Vector3(0,-.0145f,1.677f),new Vector3(.027f,.004f,.323f)).rotation=a;
                Part(PrimitiveType.Cube,ice,a*new Vector3(0,-.014f,1.68f),new Vector3(.123f,.006f,.04f)).rotation=a;
            }
        }
    }
    public static void Proof(){Capture(false);}
    public static void Film(){Capture(true);}
    private static void Capture(bool film)
    {
        try{
            EditorSceneManager.NewScene(NewSceneSetup.EmptyScene,NewSceneMode.Single);
            var root=CourierCheck.Load();var player=root.GetComponent<LunaFlowPlayer>();
            Stage();
            var camera=new GameObject("Shot").AddComponent<Camera>();
            camera.clearFlags=CameraClearFlags.SolidColor;camera.backgroundColor=Color.black;
            camera.nearClipPlane=.03f;camera.farClipPlane=45;
            camera.fieldOfView=34;camera.aspect=16/9f;camera.allowHDR=false;
            camera.renderingPath=RenderingPath.Forward;camera.allowMSAA=true;
            const int w=1920,h=1080;
            var rt=new RenderTexture(w,h,24,RenderTextureFormat.ARGB32);
            rt.antiAliasing=4;rt.Create();camera.targetTexture=rt;
            var pixels=new Texture2D(w,h,TextureFormat.RGB24,false,false);
            var sky=Shader.Find("Hidden/LunaFlow/LaunchSky");
            var contact=Shader.Find("Hidden/LunaFlow/Contact");
            if(sky==null||contact==null)throw new Exception("Stage shaders missing");
            var background=Part(PrimitiveType.Quad,new Material(sky),Vector3.zero,Vector3.one);
            background.SetParent(camera.transform,false);
            background.localPosition=Vector3.forward*30; background.localRotation=Quaternion.identity;
            float size=2*30*Mathf.Tan(Mathf.Deg2Rad*camera.fieldOfView*.5f);
            background.localScale=new Vector3(size*camera.aspect,size,1);
            var shadow=Part(PrimitiveType.Quad,new Material(contact),Vector3.zero,Vector3.one);
            shadow.rotation=Quaternion.Euler(90,0,0);
            var hips=root.GetComponentsInChildren<Transform>().First(t=>t.name=="Hips");
            // In batch mode several renders happen in a single player loop.
            // Force fresh skinning for each sampled pose, keeping the imported materials.
            var skins=root.GetComponentsInChildren<SkinnedMeshRenderer>();
            var surfaces=skins.Select(s=>{
                var obj=new GameObject("Sampled "+s.name);
                obj.transform.SetParent(s.transform,false);
                var target=new Mesh();target.MarkDynamic();
                obj.AddComponent<MeshFilter>().sharedMesh=target;
                obj.AddComponent<MeshRenderer>().sharedMaterials=s.sharedMaterials;
                s.enabled=false;
                return target;
            }).ToArray();
            var folder=film?"Sequence":"Proof";Directory.CreateDirectory(folder);
            void Shot(string id,float time,float yaw,float pitch,float distance,Vector3 target,string name){
                if(player.CurrentClipId!=id)player.Play(id);
                player.Seek(time);
                for(int i=0;i<skins.Length;++i)skins[i].BakeMesh(surfaces[i]);
                var lift=Mathf.Max(0,hips.position.y-.96f);
                shadow.position=new Vector3(0,.0002f,-.03f);
                shadow.localScale=new Vector3(1.58f+.54f*lift,1.2f+.4f*lift,1);
                camera.transform.position=target+new Vector3(Mathf.Sin(yaw)*Mathf.Cos(pitch),Mathf.Sin(pitch),-Mathf.Cos(yaw)*Mathf.Cos(pitch))*distance;
                camera.transform.LookAt(target);
                camera.Render();RenderTexture.active=rt;
                pixels.ReadPixels(new Rect(0,0,w,h),0,0);pixels.Apply();RenderTexture.active=null;
                File.WriteAllBytes(Path.Combine(folder,name+".png"),pixels.EncodeToPNG());
            }
            player.Play("courier-wave");
            if(film){
                int frame=0;
                // Each frame samples the shipped Generic clips and imported particle systems.
                for(int i=0;i<72;++i){
                    float x=i/71f, arc=Mathf.Sin(x*Mathf.PI);
                    Shot("courier-jump",i/30f,.36f-1.12f*arc-.27f*x,.134f-.105f*arc,5.07f-.14f*x,
                        new Vector3(-.02f,1.092f+.248f*arc,0),(frame++).ToString("D4"));
                }
                for(int i=0;i<108;++i){
                    float x=i/107f;
                    Shot("courier-walk",i/30f,1.2f-x*1.08f,.056f+.076f*x,4.64f+.26f*x,
                        new Vector3(0,1.087f,0),(frame++).ToString("D4"));
                }
                for(int i=0;i<96;++i){
                    float x=i/95f;
                    Shot("courier-wave",Mathf.Repeat(1.52f+i/30f,3.2f),-.37f+.76f*x,.10f-.055f*x,4.87f-1.26f*x,
                        new Vector3(-.06f,1.085f+.31f*x,0),(frame++).ToString("D4"));
                }
                Debug.Log("COURIER Captured "+frame+" frames in Unity");
            }else{
                Shot("courier-wave",.03f,.15f,.105f,4.75f,new Vector3(-.06f,1.11f,0),"wave");
                Shot("courier-walk",.11f,.87f,.13f,4.76f,new Vector3(0,1.1f,0),"walk");
                Shot("courier-jump",.92f,-.49f,.034f,4.89f,new Vector3(0,1.3f,0),"jump");
                Shot("courier-wave",3f,.31f,.058f,3.56f,new Vector3(-.06f,1.39f,0),"face");
            }
            camera.targetTexture=null;rt.Release();EditorApplication.Exit(0);
        }catch(Exception e){Debug.LogException(e);EditorApplication.Exit(1);}
    }
}
