# LunaFlow releases

![LunaFlow and Courier](Preview/Header.png)

[Steam launch guide in Korean](Steam/Launch.ko.md) · [Product and launch price](Steam/Launch.json) · [Review draft](Steam/Review.en.txt) · [Promotion plan](Steam/Promotion.ko.md)

| Reel | English | 한국어 |
| --- | --- | --- |
| 30 second trailer | [Watch](Preview/LunaFlow-EN.mp4) | [보기](Preview/LunaFlow-KO.mp4) |
| 15 second vertical edit | [Watch](Preview/LunaFlow-Short-EN.mp4) | [보기](Preview/LunaFlow-Short-KO.mp4) |

These smaller review copies are for the repository. Use the separate 1080p masters in the publishing kit for delivery. The publishing kit contains both paid and free binaries. Keep it private.

Assembly also outputs a smaller `LunaFlow-Promo.zip` containing only media and the bilingual product overview. It contains no builds, internal notes, or developer files.

## Candidate builds

From the repository root, use PowerShell, Visual Studio C++ with the Windows SDK, CMake 3.24+ and Python 3. The first build downloads the pinned dependencies. Use a new directory for each candidate. The commands below put release output beside the checkout.

```powershell
.\Build-LunaFlow.ps1 -Configuration Release -Test
$kit = Join-Path (Split-Path -Parent $PWD.Path) 'candidate-020'
.\Package-LunaFlow.ps1 -SkipBuild -Output "$kit\Builds"
.\Release\Test-Packages.ps1 -Builds "$kit\Builds"
```

The editor, helper and Unity package must match the version in the launch configuration. Packaging copies a fixed list of files and licenses. The old character, webcam tools, local models, settings, credentials and capture utilities are excluded. Keep test data outside both content folders. Test-Packages starts each extracted application in a hidden window, opens two samples, verifies stdio tool discovery and checks that the application leaves installed files untouched.

The compositor and MCP test use Node.js. Use a separate dependencies folder. These tools are unnecessary for customers.

```powershell
npm install --prefix ..\release-tools --ignore-scripts --no-audit --no-fund '@napi-rs/canvas@0.1.80' '@modelcontextprotocol/sdk@1.32.3'
$env:NODE_PATH = (Resolve-Path ..\release-tools\node_modules).Path
node .\LunaFlow\Tests\McpSdk.cjs "$kit\Builds\LunaFlow-Windows\LunaFlowAgent.exe" .\build\Release\LunaFlowConnectionTests.exe
```

Turn off external MCP in other instances before running the isolated fixture. It opens a disposable in-memory scene and rejects the proposed change. The default CTest suite uses a local mock and never requires API credentials. To test an installed local model separately, run `LunaFlowConnectionTests.exe --live-local PORT MODEL_ID` with a loopback server that implements OpenAI-compatible JSON Schema responses. This sends a generated sample and one instruction. The test checks for a proposed duplicate named ShortWave, verifies that review blocks changes, accepts it and undoes it. Use a genuinely local model. Model quality is variable.

For additional humanoid regression tests build `LunaFlowRigSamples` and pass the paths to directories containing authorized FBX or GLB fixtures as separate arguments. The tool also exercises unskinned copies in memory. See [verification scope](../LunaFlow/Docs/Implementation_Status.md).

## Verify the importer

Use a **disposable** Unity 6 project with animation, particle system, image conversion and JSON support. The checks run in a new scene. The filmed stage also uses built-in rendering, physics and IMGUI. Set the following paths to the test project and the installed editor. Close that project before batch testing.

```powershell
$project = (Resolve-Path ..\LunaFlowTestProject).Path
$unity = 'C:\Program Files\Unity\Hub\Editor\6000.3.19f1\Editor\Unity.exe'
New-Item -ItemType File -Path "$project\.lunaflow-test-project"
New-Item -ItemType Directory -Force -Path "$project\Assets\Editor"
Copy-Item .\Release\Media\Unity\*.cs "$project\Assets\Editor"
Copy-Item .\Release\Media\Unity\*.shader "$project\Assets"
.\build\Release\LunaFlowCourierTests.exe --verify-install "$kit\Builds\LunaFlow-Windows\LunaFlow-Unity" "$project"
if ($LASTEXITCODE) { throw 'Importer installation failed' }
function Invoke-CourierCheck([string]$Method) {
    $arguments = '-batchmode -force-d3d11 -projectPath "' + $project + '" -logFile "' + $project + '\' + $Method + '.log" -executeMethod ' + $Method
    $job = Start-Process -FilePath $unity -ArgumentList $arguments -WindowStyle Hidden -PassThru -Wait
    if ($job.ExitCode) { throw "Unity failed. See $Method.log" }
}
Invoke-CourierCheck 'CourierCheck.Run'
Get-Content "$project\proof.txt"
```

The test checks the actual imported prefab, avatar, runtime player, four clips, skinning, feet, hands and particles. The installer refuses to replace an existing sample. Use another test project for a fresh install.

### Compare humanoid deformation in Unity and LunaFlow

Run the following checks against a local fixture directory in the same disposable project. The test creates a separate project asset and reference file for the development character and for each input. Keep this project private. For a rigged input, the test also builds a fresh rig from its bind surface. Each character receives an arm raise, knee lift, torso turn and wave.

```powershell
cmake --build build --config Release --target LunaFlowRigSamples
.\build\Release\LunaFlowRigSamples.exe --unity-fixtures "$project" ..\humanoid-fixtures
if ($LASTEXITCODE) { throw 'Rig fixture creation failed' }
Invoke-CourierCheck 'RigTransferCheck.Run'
Get-Content "$project\rig-transfer.txt"
```

The Unity check plays each clip, seeks 17 poses and compares every skinned vertex with LunaFlow's result in metres. It fails on invalid avatars, missing meshes, non-finite coordinates, incorrect vertex counts or a maximum difference above 2 mm. This measures agreement between the two applications. Inspect unusual shapes and joint placement visually as well.

## Recreate the media

Install FFmpeg with libx264 and AAC support, plus Blender 5.x. Set FFMPEG to its executable if it is not on PATH. Allow at least 8 GB of working space. Keep the original cleared soundtrack as a separate local WAV, outside the customer folders. The editor harness should be run from the build directory or a copy of a release folder. Never put the harness into a depot.

```powershell
cmake --build build --config Release --target LunaFlowStudioCapture
Invoke-CourierCheck 'CourierStage.Film'
.\build\Release\LunaFlowStudioCapture.exe ..\shots-en film "$project"
.\build\Release\LunaFlowStudioCapture.exe ..\shots-ko film-ko "$project"
node .\Release\Media\Screenshots.cjs ..\shots-en ..\shots-ko "$kit"
$sample = "$kit\Builds\LunaFlow-Windows\LunaFlow-Unity\Samples~\AnimatedSample\Courier.lunaflow"
blender --background --factory-startup --python-exit-code 1 -P .\Release\Media\KeyArt.py -- "$sample" ..\renders 2340
node .\Release\Media\StoreArt.cjs ..\renders "$kit"
foreach ($language in 'en','ko') {
    node .\Release\Media\Trailer.cjs "../shots-$language" "$project/Sequence" "$kit/Trailers" $language render ..\original-score.wav
    node .\Release\Media\Shorts.cjs "../shots-$language" "$project/Sequence" "$kit" $language render
}
python .\Release\Assemble-Steam.py "$kit"
```

The editor modes `images`, `images-ko`, `demo` and `demo-ko` capture stills. Film modes also produce 366 raw editor frames per language. The Unity scene renders 276 frames from the imported sample. The video scripts accept `preview` to render contact sheets into a separate scratch directory. The assembly step takes posters from the trailer, checks assets, generates an offline review page and writes a private kit ZIP with a file manifest. Only the two end-user ZIPs go in Builds inside the kit. Steam preview VDFs are intentionally generated on the publishing machine after extracting the ZIPs. Nothing is uploaded by these tools.
