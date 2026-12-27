using System;
using System.Linq;
using System.IO;
using UnityEngine;
using UnityEditor;
using LunaFlow.UnityImporter;
using UnityEngine.Rendering;
using UnityEditor.SceneManagement;

public static class CourierCheck {
    static int count;
    static void Require(bool ok, string text){ if(!ok) throw new Exception(text);++count; }
    static void Print(string s){ Debug.Log("COURIER "+s);File.AppendAllText("proof.txt",s+"\n");}
    public static void Run(){
        try {
            File.WriteAllText("proof.txt","");
            EditorSceneManager.NewScene(NewSceneSetup.EmptyScene,NewSceneMode.Single);
            Print(Application.unityVersion+" - "+SystemInfo.graphicsDeviceName+" "+SystemInfo.graphicsDeviceType);
            var instance=Load();
            Check(instance);
            Print("PASS "+count+" assertions");
            EditorApplication.Exit(0);
        } catch(Exception e) {Print("FAIL "+e.ToString());EditorApplication.Exit(1);}
    }
    public static GameObject Load(){
        const string path="Assets/Courier.lunaflow";
        AssetDatabase.ImportAsset(path,ImportAssetOptions.ForceSynchronousImport|ImportAssetOptions.ForceUpdate);
        var prefab=AssetDatabase.LoadAssetAtPath<GameObject>(path);
        Require(prefab!=null,"Prefab not created");
        var instance=(GameObject)PrefabUtility.InstantiatePrefab(prefab);
        Require(instance!=null,"Cannot instantiate");return instance;
    }
    public static void Check(GameObject root){
        var p=root.GetComponent<LunaFlowPlayer>();var a=root.GetComponent<Animator>();
        Require(p!=null && p.Project!=null,"No player");
        Require(a!=null && a.avatar!=null && a.avatar.isValid,"Invalid Generic avatar");
        var skins=root.GetComponentsInChildren<SkinnedMeshRenderer>();
        var joints=root.GetComponentsInChildren<Transform>();
        Print(skins.Length+" skinned meshes, "+skins.Sum(s=>s.sharedMesh.vertexCount)+" vertices, "+skins.Sum(s=>s.sharedMesh.triangles.Length/3)+" triangles");
        Require(skins.Length==10&&skins.All(s=>s.bones.Length>0&&s.bones.All(b=>b!=null)),"Invalid bones");
        Require(p.Project.motions.Length==4&&p.Project.effectCount==2&&p.Project.boneCount==19,"Wrong asset counts");
        Require(p.Project.defaultClipId=="courier-wave","Wrong selection");
        Require(p.Project.warnings.Length==0,string.Join(", ",p.Project.warnings));
        var mesh=new Mesh();
        foreach(var motion in p.Project.motions){
            Require(p.Play(motion.id),"Play "+motion.id);
            float lo=999,hi=-999,maxHand=-999,minHand=999;int particles=0;
            for(int i=0;i<31;++i){
                float t=motion.duration*i/31;
                p.Seek(t);
                Require(p.CurrentClipId==motion.id,"Selected "+motion.id);
                foreach(var tr in joints)Require(float.IsFinite(tr.position.sqrMagnitude),tr.name);
                foreach(var s in skins){
                    s.BakeMesh(mesh);
                    Require(mesh.vertexCount==s.sharedMesh.vertexCount&&mesh.bounds.size.sqrMagnitude>0,s.name);
                }
                var foot=joints.Single(x=>x.name=="LeftFoot");
                var hand=joints.Single(x=>x.name=="RightHand");
                lo=Math.Min(lo,foot.position.y);hi=Math.Max(hi,foot.position.y);
                minHand=Math.Min(minHand,hand.position.y);maxHand=Math.Max(maxHand,hand.position.y);
                particles=Math.Max(particles,root.GetComponentsInChildren<ParticleSystem>().Sum(q=>q.particleCount));
            }
            Print(motion.id+" foot="+lo+".."+hi+" hand="+minHand+".."+maxHand+" particles="+particles);
            Require(lo>.145f&&lo<.17f,"Foot contact");
            if(motion.id=="courier-wave")Require(maxHand-minHand>.75f,"Hand does not move");
            if(motion.id=="courier-walk")Require(hi>.27f,"Foot does not lift");
            if(motion.id=="courier-jump"){Require(hi>.6f,"Jump height");Require(particles>0,"Particles did not play");}
            else Require(particles==0,"Thrusters leaked to another clip");
        }
        UnityEngine.Object.DestroyImmediate(mesh);
    }
}
