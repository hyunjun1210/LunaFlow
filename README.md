# LunaFlow

LunaFlow is a Windows animation editor for bringing a 3D character into Unity 6. Pose joints, test skinning, edit keyframes and attach particles in **Edit**. Press **Ctrl+Space** for **Preview**. Press **Esc** to return to your original camera and selection.

![Courier in LunaFlow with its timeline and joint curves](LunaFlow/Docs/Editor-Courier.png)

[한국어 안내](LunaFlow/README.ko.md) · [User manual](LunaFlow-HelpBot/Knowledge/LunaFlow_Help.en.md) · [Unity importer](LunaFlow-Unity/README.md) · [Optional connections](Release/Player/Connections.md) · [Trailer](Release/Preview/LunaFlow-EN.mp4) · [한국어 영상](Release/Preview/LunaFlow-KO.mp4)

## First animation

1. Run the extracted **LunaFlow.exe** or **LunaFlowDemo.exe** on Windows x64 with DirectX 11. English is the default. Choose Korean in **Settings > Preferences**.
2. Press Space to play Courier. Try **Walk cycle**, **Jet jump** or **Idle** in Clips. Duplicate a clip with Ctrl+D.
3. Select a hand. Use W for a move handle or E for rotation. Drag to set a key, then scrub the Curves panel. Ctrl+Z undoes the change.
4. Drop an FBX, GLB, glTF or OBJ into the editor to try a different character. For an unskinned upright humanoid, try Auto rig, check the shoulder and ribs with Weights, then inspect the arm raise and knee lift.

## Send a project to Unity 6

Choose **Export > Send to Unity 6**. Select the Unity project root, install the importer once and choose **Save to Assets**. The generated prefab uses Generic animation, a controller and LunaFlowPlayer. Drag the asset into the Hierarchy and press Play. Save changes to the same file to reimport it. Use Prefab Variants for Unity-specific changes.

The demo allows import, posing, playback and **Unity 6 > Copy sample**. Saving your own edits and exporting FBX, JSON, PNG or an edited Unity asset require the full build. The bundled samples contain an original hard-surface character and a small generated test scene. The older team FBX remains a development fixture and is excluded from commercial archives.

## Optional assistance

Core editing, rig checks, manual search and rule-based particles run offline. **Settings > AI connections** offers two paths.

- **Model API** uses a personal cloud key or a local Ollama or LM Studio server. Motion, particle and manual requests use the selected connection. Review changes in the editor before approving them. Hosted services can bill your account.
- **External MCP** lets a trusted client read the current scene and submit a proposal. Confirm each change in the editor. Access lasts until you turn it off or exit.

No cloud key is bundled. The worker is a native Windows executable. Read the [data and privacy notes](Release/Player/Connections.md) before enabling a connection. The separate developer webcam module is outside the product ZIPs.

## Build and test

Use Visual Studio 2022 or newer with Desktop development with C++, the Windows SDK and CMake 3.24 or newer. Install Python 3 to include the model transport and tracker fixtures. First configuration retrieves pinned Assimp and JSON sources. Keep the native tools together.

```powershell
.\Build-LunaFlow.ps1 -Configuration Release -Test
.\Package-LunaFlow.ps1 -SkipBuild -Output .\dist\candidate
.\Release\Test-Packages.ps1 -Builds .\dist\candidate
```

Packaging requires a fresh output directory. It creates separate full and demo folders and ZIPs. The source build stages optional webcam setup scripts for development. No tracking models, developer services or .NET runtime are bundled.

See the [release workflow](Release/README.md), [verification notes](LunaFlow/Docs/Implementation_Status.md), [rigging notes](LunaFlow/Docs/RigEditor.ko.md) and [third-party notices](LunaFlow/THIRD_PARTY_NOTICES.md).
