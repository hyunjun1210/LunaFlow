# LunaFlow Project Importer for Unity 6

Import a saved **.lunaflow** file directly into a Unity project. The importer creates a reusable animated asset with its skeleton, skinned meshes, materials, Generic animation clips, controller, LunaFlowPlayer and supported effects.

## Install once per project

1. Open **Export > Send to Unity 6** in LunaFlow. In the demo choose **Unity 6**. Select the project folder containing Assets, Packages and ProjectSettings.
2. Choose **Install importer**. The editor adds an embedded package at `Packages/com.lunaflow.unity-importer`. It leaves existing packages and the manifest intact. Check an existing dependency in Package Manager before continuing.
3. Choose **Save to Assets** or **Copy sample**. Wait for Unity to finish compiling. Drag the imported .lunaflow asset from Project to the Hierarchy. Press Play.
4. Edit and save the same .lunaflow file to update it. Keep scene-specific changes in a Prefab Variant. Check the embedded package, source asset and corresponding .meta files into your project.

For a manual install, choose **Install package from disk** in Unity Package Manager and select this folder's package.json. Keep that folder available to the project. A project should have only one importer for the extension. Remove a previous installation deliberately before switching methods.

## Try the sample

The Windows package includes **Courier** and **Wave** under Samples~/AnimatedSample. The source checkout includes Wave. The CMake LunaFlowSamples target generates Courier in the build output. Copy the sample into Assets or import the samples from Package Manager. The sample button always copies the original Courier, including its four animations and two jump thrusters. It preserves an existing file.

```csharp
using LunaFlow.UnityImporter;
using UnityEngine;

public sealed class CourierControls : MonoBehaviour
{
    [SerializeField] private LunaFlowPlayer player;
    public void Wave() => player.Play("courier-wave");
    public void Walk() => player.Play("courier-walk");
    public void Jump() => player.Play("courier-jump");
    public void InspectLanding() { player.Play("courier-jump"); player.Seek(1.5f); }
    public void Resume() => player.Resume();
}
```

Assign the imported object's LunaFlowPlayer in the Inspector. Play accepts a clip ID or display name. Seek uses seconds and pauses playback. Set the import sampling rate in the asset Inspector. Original key times are retained.

## Compatibility

- Unity 6, schema `lunaflow.project` 1, `lunaflow.clip` 1, left-handed metre units with +Y up and xyzw quaternions. Skinning supports four weights per vertex. Missing animation channels use the reference pose.
- The rig is Generic. Configure Humanoid retargeting separately. The importer runs in the Unity Editor. A game build uses the generated assets and runtime components.
- Prefer embedded textures. External references must resolve under Assets or Packages. Check your shader in the target render pipeline. Built-in and URP have defaults. HDRP needs separate validation.
- Particle appearance can differ across renderers. Trail, Sparks and Aura use approximate conversions. Seeking a world-space emitter cannot reproduce every previous movement.
- If the Inspector shows an error, check Console, the package installation and the project schema. Keep your source project safe before replacing an imported asset.
- The alternative FBX bundle has its own scripts. This package handles the .lunaflow extension only.
