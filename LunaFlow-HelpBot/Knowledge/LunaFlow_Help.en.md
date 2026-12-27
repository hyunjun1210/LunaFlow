# LunaFlow manual

## Start with Courier {#start}
Keywords: start, quick start, getting started, tutorial, courier, first steps, sample, demo

Press Space to watch Courier wave. Pick Walk cycle or Jet jump in Clips, then press Ctrl+Space to see the animation without editing handles.

To try a change, duplicate a motion with Ctrl+D. Pause, click a joint, press E and drag a ring. The timeline records the change at the playhead. Ctrl+Z undoes it.

The full edition saves your project with Ctrl+S. In the demo, try Unity 6 > Copy sample to test the included character in a Unity scene. Demo edits last until you close the scene.

## Edit and Preview {#workspace}
Keywords: edit, preview, workspace, layout, panel, scene tree, search, hierarchy, inspector, ctrl+f, ctrl+space, tabs

Edit keeps the scene tree, Clips, FX, properties and timeline together. Select an object, joint or effect to see its controls. Press Ctrl+F to search the scene by name.

Ctrl+Space switches to Preview. Press Space to play or pause, use the arrow keys to step and press F to frame the character. Esc restores the editing view and selection.

## Move the camera {#camera}
Keywords: camera, orbit, zoom, pan, move the camera, viewport, navigation, wasd, fly, orthographic, frame all

Drag with the right mouse button or Alt + left button to orbit. Drag with the middle button to pan. Scroll to zoom.

Hold the right mouse button and use WASD to fly, Q and E to move down and up, and Shift for faster travel. While flying, scroll to adjust travel speed.

F frames the selection. Shift+F frames the whole scene. Click an axis at the top right for a straight view. Numpad 5 toggles orthographic projection.

## Keyboard shortcuts {#shortcuts}
Keywords: keyboard, shortcuts, shortcut, keymap, hotkeys, hotkey, f1, undo, redo

F1 opens the complete shortcut list. Shift+F1 opens this helper.

- Ctrl+Z undoes an edit. Ctrl+Y redoes it.
- W, E and R select Move, Rotate and Scale.
- Space plays or pauses. Left and Right step through frames.
- Ctrl+D duplicates the current motion or effect.
- K inserts a key. Delete removes the selected key or effect.
- Ctrl+O opens a project. Ctrl+S saves and Ctrl+Shift+S saves a new copy in the full edition.

Click the viewport first if a text field has keyboard focus.

## Pose a hand or foot {#transform}
Keywords: transform, move a joint, rotation, rotate, scale, gizmo, ik, inverse kinematics, wrist, hand, foot

Select a hand in the scene tree and press W. With Keep limb length (IK) on, dragging the hand also bends the elbow. The same control works for a foot and knee on a compatible chain.

Press E and drag a ring to rotate one joint. Double-click a numeric property to type a value. Moving the whole object changes its placement across motions. Moving a joint adds a key only to the current motion.

## Import a character or prop {#character}
Keywords: import model, import character, gltf, glb, obj, fbx, drop, prop, attach, parent, mesh, textures

Drop an FBX, glTF, GLB or OBJ into the editor or choose Import model. Review the scale and import mode. Open the model as a character to start a scene, or add it as a prop to keep the current character.

For a handheld prop, select the prop, choose the hand as its attachment and adjust the local transform. Check the motion in Preview. Keep any external textures beside the original file when importing.

## Check a humanoid rig {#autorig}
Keywords: auto rig, autorig, rigging, skeleton, skin, skin weights, arm, stretching, torso, armpit, wings, shoulders, knee lift, rig check, refit

Choose Auto rig character for an upright, unskinned humanoid. A T or A pose with space between arms and torso gives the clearest result. Loose clothing, joined surfaces and hidden ankles can make the estimate less reliable.

Try the arm raise, knee lift, torso turn and wave checks in Clips. Inspect Skin weights on the upper arm. The sleeve should follow the arm while the ribs stay in place. Press Esc to return to the motion.

If the torso follows the sleeve, undo and inspect the source mesh around the armpit. Separate any unintended connections and reimport. The automatic rig builds a body skeleton. Detailed facial, garment and finger rigs need a DCC tool.

## Animate with keyframes {#keyframes}
Keywords: key, keyframe, keyframes, curves, graph, channel, scrub, timeline, motion, clip, retime, duration, loop, play, playback, animation

Open View > Motion curves to inspect Rotation, Position or Scale for the selected joint. Drag on the graph to scrub. Hold Alt to skip key snapping. Ctrl+click X, Y or Z to isolate a channel. Choose Assistant to open the motion composer.

Pick a motion and duplicate it first if you want to keep the original. Click the timeline, select a joint and rotate it to record a pose. Move the playhead and repeat. Press K or I to key the current pose.

Drag a diamond to move a key. Esc cancels the drag. Double-click a key for its timing and delete options. Changing a motion's duration retimes its keys.

Use Up and Down to travel between keys and Home and End to jump to the ends of the motion.

## Build a sword swing {#sword}
Keywords: sword, slash, swing, attack, sword swing, blade

On a rigged humanoid, attach your prop to a hand and make a new motion. Key the guard pose, twist the chest into the wind-up, move the hand across the body and return to guard. Add a blade trail to the hand and adjust its orientation.

With a model connected, try asking the motion assistant to create a 1.2-second right-handed sword swing. Inspect foot placement and adjust the timing for your particular character.

## Ask for a motion edit {#ai-chat}
Keywords: prompt, assistant, motion assistant, chat, natural language, request, plan, edit motion, ai chat

Select a motion or joint. Connect a model and try “Duplicate the selected motion. Name the copy ShortWave.” Press Ctrl+Enter. Check each target and value in Review proposed edit. Choose Apply edit or Decline. Use Stop to interrupt changes and Ctrl+Z to undo. Ask for one change at a time with small models. A valid plan can still misunderstand your request.

For an external MCP assistant, copy the prompt into that assistant. Inspect the proposed actions inside LunaFlow and choose whether to apply them. A changed scene can invalidate the proposal. Ask the assistant to read the scene again.

## Time a particle effect {#vfx}
Keywords: effects, effect, particle, particles, vfx, spark, fire, smoke, magic, trail, aura, explosion, emission, seed

Open FX, choose the attachment joint and click a preset. Select the effect to change its emitter shape, rate, color, size, speed and lifetime.

Drag either end of an effect bar to change its active interval. Drag the middle to move the whole interval. Scrub the timeline and check the result in Preview.

The flame, smoke and magic presets are handy starting points. Adjust the offset and direction after attaching an effect to a moving hand.

## Describe a particle preset {#vfx-ai}
Keywords: vfx ai, particle prompt, rules, local rules, particles per second, lifetime, prompt effect

Open FX and choose Rules for an offline preset. Try “blue magic particles rate 80 lifetime 1.5 size 0.12 radius 0.3”. English and Korean keywords, colors and numbers are supported.

Model mode uses the connection from Settings > AI connections. Try “Reduce the selected particle size by half.” The response can only request supported effect edits.

## Optional webcam capture {#mocap}
Keywords: webcam, mocap, motion capture, record, tracking, mediapipe

Webcam capture requires the optional tracking components and a compatible humanoid. The optional developer tracker is not included in the Windows retail or demo packages. A webcam is unnecessary for normal posing and animation.

If installed, open the webcam panel, stand fully in view and hold still for calibration. Use Space to start or stop a take. Review the take, trim it and keep or discard it. Tracking is intended for one person facing the camera.

## Save or reopen a scene {#save}
Keywords: save, save as, open project, project file, ctrl+s, backup, unsaved, lunaflow file

In the full edition, Ctrl+S saves the complete .lunaflow project, including the character, rig, motions, effects and view. Ctrl+Shift+S creates a copy. Ctrl+O opens an existing project. Keep a separate backup before testing major changes. Particle effects may include the prompt that created them. Check before sharing.

File > Save current motion writes just the selected motion as JSON. Use File > Import motion to load it onto a compatible skeleton.

The demo lets you import, pose and play. Saving edits and exporting files require the full edition.

## Choose an export format {#export}
Keywords: export, bake, baked, skeleton json, png, screenshot, fbx export, bundle

The full edition has several export choices.

- Send to Unity 6 uses the original .lunaflow project.
- Character + all motions FBX writes a skinned character with multiple animation takes.
- Unity FBX bundle includes FBX, metadata and companion scripts.
- Final poses samples local transforms at the chosen export rate.
- Skeleton JSON describes the hierarchy. Preview PNG saves a still.

Set the export sample rate under Settings > Preferences.

## Send a scene to Unity 6 {#unity}
Keywords: unity, unity 6, importer, unity importer, install importer, package manager, assets, prefab, animator, lunaflowplayer, hierarchy, reimport

1. Choose Export > Send to Unity 6. In the demo, click Unity 6.
2. Choose the Unity project folder containing Assets, Packages and ProjectSettings.
3. Install the importer once. This adds a package under Packages. If Unity already lists the importer, check that it resolves in Package Manager.
4. Choose Save to Assets or Copy sample. Wait for Unity to compile.
5. Drag the imported asset from Project into the Hierarchy and press Play. LunaFlowPlayer starts the selected motion.

Saving changes to the same file refreshes the generated assets. Use a Prefab Variant for Unity-only edits. For a manual install, copy the package.json path and use Package Manager > Install package from disk.

## Language and playback settings {#settings}
Keywords: language, english, korean, change language, settings, preferences, fps, vsync, frame rate, display, dpi

Open Settings > Preferences to change between English and Korean. Your language choice is stored under your Windows account.

Timeline FPS controls frame steps. Export FPS controls how often poses are sampled. The frame limit and VSync affect display performance. Windows display scaling controls the interface size.

## Connect a model or external agent {#ai-setup}
Keywords: api key, api, model api, ai connections, byok, mcp, local llm, local model, ollama, lm studio, anthropic, gemini, openai, openrouter, codex, connection

Open Settings > AI connections. Editing and the manual work without a connection.

Model API lets you use your own provider key and model ID. Requests may incur provider charges. Leave Remember off for this session only. To run locally, start Ollama or the LM Studio server on this PC, choose its port and select an installed model. Local servers use the loopback address and receive no provider key.

External MCP enables tools for this Windows session. Copy the configuration to your assistant and reconnect. It can read scene details and propose changes. Review proposals in the editor. Turn off MCP when done.

## Find answers in the manual {#helpbot}
Keywords: help, helper, manual, documentation, offline, shift+f1, question

Press Shift+F1 and select Manual. Ask about a feature, for example “How do I import a GLB?” or “How do I check skin weights?” The manual works offline.

Model sends your question, recent conversation, relevant manual sections and editor context to the selected provider. Use New chat to clear this conversation. Answers from the helper are informational.

## Troubleshoot playback and connections {#troubleshooting}
Keywords: error, problem, troubleshooting, failed, missing, blank, invisible, 401, 403, 429, timeout

If you lose sight of the model, press Shift+F. If a pose stays still, check the active motion, playhead and bind-pose setting.

For connection errors, check the provider, exact model ID and limits. For a local model, check that the server is running on the selected port. If an external tool cannot find the scene, enable MCP in one LunaFlow window and restart the tool.

If Unity shows a file instead of a prefab, let scripts finish compiling and check the first error in the Unity Console. Confirm that the importer appears in Package Manager.
