using UnityEditor;
using UnityEditor.AssetImporters;
using UnityEngine;

namespace LunaFlow.UnityImporter.Editor
{
    [CustomEditor(typeof(LunaFlowProjectImporter))]
    public sealed class LunaFlowImporterInspector : ScriptedImporterEditor
    {
        public override void OnInspectorGUI()
        {
            serializedObject.Update();
            EditorGUILayout.LabelField("LunaFlow project", EditorStyles.boldLabel);
            EditorGUILayout.PropertyField(serializedObject.FindProperty("sampleRate"), new GUIContent("Animation sample rate (fps)"));
            EditorGUILayout.PropertyField(serializedObject.FindProperty("importEffects"), new GUIContent("Import effects"));
            EditorGUILayout.PropertyField(serializedObject.FindProperty("materialShader"), new GUIContent("Material shader", "Leave empty to use the default Built-in or URP shader."));
            ApplyRevertGUI();
            var importer = (LunaFlowProjectImporter)target;
            var root = AssetDatabase.LoadAssetAtPath<GameObject>(importer.assetPath);
            if (root == null) return;
            var player = root.GetComponent<LunaFlowPlayer>(); var project = player == null ? null : player.Project;
            if (project == null) return;
            EditorGUILayout.Space(); EditorGUILayout.LabelField("Imported assets", EditorStyles.boldLabel);
            EditorGUILayout.LabelField("Bones / meshes / effects", project.boneCount + " / " + project.meshCount + " / " + project.effectCount);
            foreach (var motion in project.motions)
            {
                EditorGUILayout.ObjectField(motion.displayName + " (" + motion.duration.ToString("0.###") + "s)", motion.clip, typeof(AnimationClip), false);
            }
            foreach (string warning in project.warnings) EditorGUILayout.HelpBox(warning, MessageType.Warning);
            EditorGUILayout.HelpBox("Drag this asset into the Hierarchy or add it below. Saving the source project refreshes this asset.", MessageType.Info);
            if (GUILayout.Button("Add to active scene"))
            {
                var instance = PrefabUtility.InstantiatePrefab(root) as GameObject; Undo.RegisterCreatedObjectUndo(instance, "Add LunaFlow project"); Selection.activeGameObject = instance;
            }
        }
    }

    [CustomEditor(typeof(LunaFlowPlayer))]
    public sealed class LunaFlowPlayerInspector : UnityEditor.Editor
    {
        private int selected = -1;
        public override void OnInspectorGUI()
        {
            DrawDefaultInspector(); var player = (LunaFlowPlayer)target;
            if (player.Project == null || player.Project.motions == null || player.Project.motions.Length == 0) return;
            var motions = player.Project.motions; var labels = new string[motions.Length]; for (int i = 0; i < labels.Length; ++i) labels[i] = motions[i].displayName;
            if (selected < 0)
                selected = System.Array.FindIndex(motions, m => m.id == player.Project.defaultClipId);
            selected = EditorGUILayout.Popup("Motion", Mathf.Clamp(selected, 0, labels.Length - 1), labels);
            using (new EditorGUI.DisabledScope(!Application.isPlaying))
            {
                if (GUILayout.Button("Play motion")) player.Play(motions[selected].id);
                using (new EditorGUILayout.HorizontalScope())
                {
                    if (GUILayout.Button("Pause")) player.Pause();
                    if (GUILayout.Button("Resume")) player.Resume();
                }
                if (Application.isPlaying)
                {
                    int active = System.Array.FindIndex(motions, m => m.id == player.CurrentClipId);
                    if (active < 0) return;
                    float time = player.CurrentTime;
                    EditorGUI.BeginChangeCheck(); time = EditorGUILayout.Slider("Time (s)", time, 0, motions[active].duration);
                    if (EditorGUI.EndChangeCheck()) player.Seek(time);
                }
            }
            if (!Application.isPlaying) EditorGUILayout.HelpBox("Enter Play mode to play or scrub a motion.", MessageType.Info);
        }
    }
}
