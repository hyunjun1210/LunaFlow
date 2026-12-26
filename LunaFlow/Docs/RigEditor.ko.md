# LunaFlow 편집기 설계와 리깅 검증

**편집에서 고치고, 미리보기에서 결과를 본다.** 캐릭터 배치, 포즈, 효과는 같은 장면의 같은 시각을 다룬다. 손에 붙인 효과를 옮기려고 전체 작업 화면을 바꿀 이유가 적다. 반대로 결과를 감상할 때는 그리드, 선택 표시, 손잡이를 모두 숨기고 싶다. 이 차이를 상단 두 화면의 기준으로 정했다.

![편집에서 관절과 동작을 함께 다루는 화면](UI.png)

## 처음 1분

1. 기본 캐릭터를 연 상태에서 왼쪽 **동작 → 리깅 점검 → 팔 올리기**를 누른다. 소매와 옆구리 사이에 배경이 보이는지 살핀다. **가중치**를 켜면 선택한 관절이 영향을 주는 정점이 표시된다.
2. **무릎 굽히기**, **몸통 돌리기**, **손 흔들기**를 바꿔 재생한다. 점검에는 별도 재생 시간이 있다. `Esc`로 원래 클립에 돌아가거나 **클립 추가**로 편집 가능한 동작을 만든다.
3. 편집 화면에서 캐릭터 이름을 고르면 오브젝트를 배치한다. 관절을 고르면 현재 클립을 편집한다. **효과**를 열면 같은 장면에서 부착 관절과 재생 구간을 다룬다.
4. **미리보기** 또는 `Ctrl+Space`로 크게 본다. `Space`는 재생과 일시 정지, 방향키는 한 프레임 이동, `F`는 전체 보기다. 미리보기에서 다른 동작을 확인하거나 카메라를 돌려도 편집 화면의 선택과 시각, 구도가 유지된다. `Esc`로 돌아온다.

![미리보기에서 보는 동일한 동작](UI-Preview.png)

## 다른 모델로 작업하기

1. 편집 화면에 FBX, glTF, GLB, OBJ 파일 하나를 끌어놓는다. 장면을 교체할지, 모델을 추가할지, 기존 캐릭터에 동작만 옮길지 고른다. OBJ에는 동작 선택지가 없다. `.lunaflow` 파일을 놓으면 프로젝트를 연다.
2. `Ctrl+F`로 장면을 검색한다. `오른손`, `RightHand`, `right hand`처럼 입력하고 방향키와 `Enter`로 선택한다. 속성의 관절 목록에서도 검색할 수 있다. 작은 창에서는 아래쪽 **동작 요청 열기**로 대화를 펼친다.
3. 선택한 손에 **효과 → 마법**을 추가한 뒤 다른 관절을 찾아 두 번째 효과를 추가해 본다. 타임라인의 효과 막대 양 끝을 끌면 시작과 끝이 바뀐다. 짧게 만든 막대는 가운데를 끌어 옮긴다. 드래그 중에는 `Esc`, 완료 후에는 `Ctrl+Z`로 취소한다.
4. `Ctrl+S`로 장면 전체를 저장한다. 파일을 다시 열어 클립과 효과가 각 관절을 따라가는지 본다. `F1`은 단축키 목록이고 `Shift+F1`은 사용 도우미다.

![손에 붙인 효과와 편집 가능한 재생 구간](UI-Particles.png)

## 16개 도구에서 비교한 작업 흐름

각 제품의 공식 사용자 문서에서 실제 조작과 화면 배치를 비교했다. 오른쪽 열은 LunaFlow의 설계 판단이다. 아래 내용은 제품별 사용률이나 사용자 실험 결과를 뜻하지 않는다.

| 도구와 공식 자료 | 확인한 조작 | LunaFlow의 선택 |
| --- | --- | --- |
| Unity [Game 뷰](https://docs.unity3d.com/6000.0/Documentation/Manual/GameView.html) · [Inspector](https://docs.unity3d.com/6000.0/Documentation/Manual/UsingTheInspector.html) · [Animation](https://docs.unity3d.com/6000.0/Documentation/Manual/animeditor-UsingAnimationEditor.html) | 결과를 보는 뷰와 선택 항목의 속성을 편집하는 창이 있고, 애니메이션 창은 계층과 선택을 공유한다. | 상단은 편집과 미리보기 두 개로 한정했다. 오른쪽 패널은 선택을 따라간다. 미리보기는 LunaFlow 뷰포트의 재생 결과이며 Unity 런타임과는 조명 및 재질이 다를 수 있다. |
| Blender [영역](https://docs.blender.org/manual/en/5.0/interface/window_system/areas.html) · [Outliner](https://docs.blender.org/manual/en/5.0/editors/outliner/selecting.html) · [포즈 변환](https://docs.blender.org/manual/en/latest/animation/armatures/posing/editing/transform.html) · [Dope Sheet](https://docs.blender.org/manual/en/5.3/editors/dope_sheet/navigating.html) | 영역을 나눠 두고 트리와 뷰포트의 선택을 연결한다. 로컬 회전축과 키 요약 행을 쓸 수 있다. | 장면 트리를 상시 표시한다. 선택한 관절의 원래 이름과 로컬 변환을 보여 준다. 전체 키와 선택 관절의 키를 두 줄로 분리했다. |
| Autodesk Maya [Time Slider](https://help.autodesk.com/cloudhelp/2026/ENU/Maya-Customizing/files/GUID-827ED8CD-C6AA-4495-8B5E-2FC98C8D49EE.htm) | 시간 막대에서 키를 옮기면서 뷰포트를 확인할 수 있다. | 선택 행에서 키를 끌면 목표 프레임을 표시한다. 버튼을 놓을 때 한 번만 반영한다. 이미 키가 있는 곳은 덮어쓰지 않는다. |
| Unreal Engine [Sequencer](https://dev.epicgames.com/documentation/en-us/unreal-engine/sequencer-cinematic-editor-unreal-engine) | 트랙을 검색·필터링하는 목록과 시간축을 연결한다. | 왼쪽에서 오브젝트와 관절을 검색한다. 효과를 선택하면 아래 행이 재생 구간을 보여 준다. |
| Godot [Animation 패널](https://docs.godotengine.org/en/stable/tutorials/animation/introduction.html) | 각 트랙이 노드 경로와 속성을 가리킨다. | 화면에는 읽기 쉬운 관절 이름을 쓰고, 키 이동은 선택한 뼈의 경로와 해당 클립을 사용한다. |
| Cascadeur [Main Controls](https://cascadeur.com/help/getting_started/main_controls) | 선택한 프레임을 포인터로 옮길 수 있다. | 자주 쓰는 한 키 이동을 왼쪽 드래그에 배치했다. 기존 카메라 조작과 충돌하는 휠 조합은 피했다. |
| Autodesk MotionBuilder [Character keyframing](https://help.autodesk.com/cloudhelp/2026/ENU/MotionBuilder-Character-Animation/files/Character-Animation/GUID-78D45F3F-DBB7-43CB-86F9-69C6BF2A88A2.html) | 키를 기록한 신체 범위를 색으로 구분하는 힌트가 있다. | 전체 키와 선택한 관절의 키를 위치, 행 이름, 색으로 함께 구분한다. |
| Adobe [Mixamo](https://helpx.adobe.com/creative-cloud/help/animate-characters-mixamo.html) | 캐릭터를 선택하거나 올린 뒤 동작을 적용한다. | 모델을 불러오면 가능한 점검 동작을 그 자리에서 실행한다. 프로젝트에 보관할 동작만 클립으로 추가한다. |
| Reallusion iClone [Timeline 선택](https://manual.reallusion.com/iClone-8/Content/ENU/8.0/51-Animation-Timeline-Editing/Selecting_Data_in_Timeline.htm) | 키와 클립을 클릭해 선택하고 강조 표시한다. | 클립 선택과 키 선택을 별도로 강조한다. 키를 더블 클릭하면 시간 입력과 삭제가 열린다. |
| Spine [Dopesheet](https://esotericsoftware.com/spine-dopesheet) | 뼈와 속성 행의 선택이 뷰포트 및 트리와 연결된다. | 관절을 선택하면 트리 경로, 속성, 가중치, 선택 키 행이 함께 바뀐다. |
| Rive [Timeline](https://rive.app/docs/editor/animate-mode/timeline) | 동작 목록에서 복제·삭제하고 눈금을 끌어 재생 위치를 바꾼다. | 클립 옆에 생성·설정·복제·삭제를 모으고 빈 눈금을 끌어 탐색한다. |
| Live2D Cubism [애니메이션 만들기](https://docs.live2d.com/en/cubism-editor-tutorials/animator/) | 반복할 움직임을 템플릿으로 저장할 수 있다. | 점검 동작을 실제 편집 키로 전환한다. 같은 동작을 다시 추가해도 기존 클립을 보존한다. |
| SideFX Houdini [Playbar](https://www.sidefx.com/docs/houdini/anim/playbar.html) | 재생 상태에 따라 재생 버튼이 일시 정지로 바뀐다. | 처음·이전·재생·다음·끝·반복을 묶고 편집과 미리보기에 같은 순서로 배치했다. |
| Krita [Animation Timeline Docker](https://docs.krita.org/en/reference_manual/dockers/animation_timeline.html) | 프레임 편집과 이동 버튼을 타임라인 가까이에 둔다. | 프레임 번호, FPS, 재생 제어를 같은 도구 막대에 두고 좁은 창에서는 줄을 나눈다. |
| Pencil2D [User’s Manual](https://www.pencil2d.org/doc/user-manual.html) | 이전·다음 그림을 겹쳐 비교하는 어니언 스킨이 있다. | 3D에서 여러 실루엣을 겹치면 팔과 몸통 경계를 읽기 어렵다. 이번 범위에서는 기준 자세와 한 프레임 이동을 제공한다. |
| Roblox Studio [Animation Editor](https://create.roblox.com/docs/animation/editor) | 타임라인에 입력한 포즈 사이를 보간한다. | 리깅 점검에 회전 키를 넣어 중간 프레임을 직접 수정할 수 있게 했다. 각 클립의 시작과 끝은 기준 자세로 맞췄다. |

### 줄인 단계와 유지한 구분

- **위치와 포즈**는 적용 범위가 다르다. 장면 루트 선택은 배치, 관절 선택은 키 편집으로 연결한다. 조작 대상을 속성 제목으로 구분한다.
- **효과**는 화면을 차지하던 별도 작업 공간에서 왼쪽 아래 목록으로 옮겼다. 선택한 효과의 켜짐 상태, 부착 관절, 시간 구간을 한 화면에서 본다. 클립을 삭제하면 전용 효과도 정리하며, 실행 취소로 함께 복원한다.
- **대화**는 선택한 대상에 맞게 동작 요청 또는 VFX AI를 보여 준다. 대화 영역을 접으면 속성 공간이 늘어난다. 네트워크 연결 없이도 포즈와 키, 리깅 점검, 로컬 효과를 편집할 수 있다.
- **색과 기호**는 선택 상태, 시간, 관절 영향도처럼 의미가 있는 곳에 쓴다. 도구 기호는 [Lucide](https://lucide.dev/guide/)의 선형 아이콘을 사용했다. [라이선스](https://lucide.dev/license)와 [제공된 저작권 표시](../../third_party/lucide/LICENSE)를 확인할 수 있다.

![동일한 편집기에서 효과 목록과 재생 구간을 확인하는 화면](UI-VFX.png)


## 팔과 몸통을 분리해서 확인하는 법

팔을 올린 상태에서 옆구리가 딸려 올라오는 현상은 소매와 몸통의 경계에서 확인한다. 뼈 그림을 숨겨도 실루엣은 같아야 한다. 오른쪽 위팔을 선택했을 때 가중치 색이 겨드랑이 아래나 바지까지 번지는지도 확인한다. 기준 자세에서 팔과 옷이 서로 닿아 있더라도 영향을 주는 관절은 다르다.

![동일한 팔 자세에서 관찰한 보정 전후의 몸통 실루엣](Rig-Comparison.png)

왼쪽은 이전 버전에서 계산한 가중치, 오른쪽은 새 가중치다. 같은 모델과 시점에서 소매 아래를 비교한다. 재질과 조명은 두 화면에서 동일하게 설정했다.

![오른쪽 위팔의 영향도와 겨드랑이 아래의 빈 공간](UI-Weights.png)

- **기본 캐릭터**는 원본 FBX에서 확인한 46개 메시의 구성과 기준 형태를 대조한다. 옷에서 연결된 면을 따라 가중치를 배분하고 단추와 가방, 손발 장식을 따로 처리한다. 편집기의 복장 색은 재질이 없는 기본 모델을 위한 표시 색이다. 내보낼 때 원본 재질에 덧칠하지 않는다.
- **이전 프로젝트**는 열 때 사용자가 수정한 스킨을 유지한다. 해당 캐릭터를 고르고 **편집 → 기본 캐릭터 스킨 보정**을 실행하면 기존 뼈대와 클립을 두고 가중치를 다시 계산한다. `Ctrl+Z`로 되돌릴 수 있다. 미리보기나 리깅 점검 중이면 먼저 `Esc`로 나온다.
- **새 모델**은 똑바로 서 있는 사람형이 기준이다. 팔을 내린 자세, A자와 T자, 큰 머리, 분리된 장갑이나 부츠를 포함해 체형과 메시 연결 상태를 이용한다. 몸에 붙은 주머니는 몸통에, 분리된 손은 손목에 가깝게 묶는다. 원본에 스킨이 들어 있으면 기존 리그를 먼저 사용한다.
- **손목과 골반이 붙은 메시**는 좁은 연결부 양쪽에 작은 닫힌 경계가 확인되는 경우에 한해 자동 리깅 결과에서 분리하고 막는다. 원본 파일은 바뀌지 않는다. 의도한 연결이라면 실행 취소 후 `Shift`를 누른 채 자동 리깅을 클릭해 기존 면을 유지한다.
- **손발을 직접 옮길 때**는 관절을 선택하고 `W`로 이동한다. 두 개의 뼈가 이어진 손목과 발목에서 **손발 이동 시 길이 유지 (IK)**를 켜면 팔꿈치나 무릎을 굽혀 목표에 도달한다. 닿지 않는 곳은 도달 범위로 제한한다. 손발의 방향을 보존하며 세 관절의 회전 키를 한 번에 만들고 한 번에 취소한다. 속성의 숫자 입력은 계속 로컬 좌표를 바꾼다. 비균일한 스케일이나 특수 보조 뼈가 있는 리그는 IK를 끄고 직접 편집한다.

## 검증 범위와 한계

| 대상 | 무엇을 확인했나 |
| --- | --- |
| 원본 캐릭터 | 45,106개 정점, 78,400개 삼각형에 대한 기준 자세, 팔·다리·몸통 동작, 소매와 옷 장식의 영향, 저장 후 다시 열기, 기존 가중치 보정. 팔을 돌린 54개 자세에서 각각 23개 높이로 몸통을 잘라 옆구리가 팔 쪽으로 늘어나는지 측정했다. |
| 외부 캐릭터 8종 | [Vuena의 CC0 샘플](https://github.com/Vuena/free-low-poly-characters-cc0/tree/2c7dcbf)을 FBX와 GLB 두 형식으로 확인했다. 두 형식에 같은 모델과 동작이 들어 있다. 16개 파일에서 각각 10개 클립을 샘플링하고 기본 뼈대로 동작을 옮겼다. 원래 리그를 검사한 뒤 기준 자세의 정점만 남긴 복사본에 자동 리깅을 다시 적용했다. |
| 연속 표면 6종 | Blender에서 팔 각도, 머리 크기, 어깨너비, 골반 간격을 바꿔 제작했다. 소매와 몸통이 하나의 표면인 경우, 손목과 골반이 붙은 경우를 포함한다. 팔을 올리면서 몸통으로 새는 영향과 삼각형의 늘어남을 측정했다. |
| 번호형 뼈대 2종 | Khronos의 [Cesium Man](https://github.com/KhronosGroup/glTF-Sample-Assets/tree/main/Models/CesiumMan)과 [Rigged Figure](https://github.com/KhronosGroup/glTF-Sample-Assets/tree/main/Models/RiggedFigure) GLB로 확인했다. 팔 관절의 번호가 반대로 붙은 경우에도 같은 쪽 부모 관절을 따라간다. 원본은 Cesium 제작, [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)이며 저장소에는 포함하지 않는다. |
| 편집과 재생 | DX11 WARP로 한국어와 영어, 100·125·150·200% 배율을 확인했다. 884×556, 1366×650, 1280×645, 1920×970과 일반 창 크기에서 점검했다. 키 이동·충돌 방지·취소, 저장과 닫기, 미리보기에서 복귀할 때의 선택·시간·카메라 복원을 검사한다. |
| 외부 편집기 | Blender에서 내보낸 FBX의 스킨과 반복 자세를 확인했다. Unity 6000.3.19f1에서 `.lunaflow`와 FBX + 매니페스트를 불러와 46개 스킨과 5개 클립을 비교했다. 두 가져오기 경로의 좌표 방향을 맞추고 애니메이션 키 압축을 꺼서 관절 위치를 대조했다. |

자동 판정은 관절 이동량, 좌표의 유효성, 기준 자세와의 차이, 의도하지 않은 정점 이동 같은 측정값에 한정한다. 드레스처럼 다리 구분이 없거나 몸 전체가 붙은 메시, 의도적인 날개, 동물형이나 사용자 정의 뼈대에는 보정 결과를 보장할 수 없다. 관절 위치가 추정값으로 표시되면 가중치와 측면 실루엣을 함께 확인한다. 실시간 웹캠과 온라인 에이전트는 별도 장치와 서비스 설정이 필요하다.

## 같은 조건으로 확인하기

기본 빌드에는 외부 검증용 캐릭터가 필요 없다. 저장소 루트에서 Windows x64용 Release 빌드를 만들고 다음을 실행한다. [기본 캐릭터 검사](../Tests/AssetTests.cpp)와 [사용 흐름 검사](../Tests/UiTests.cpp)는 이 과정에 포함된다.

```powershell
cmake --build build --config Release --parallel 6
ctest --test-dir build -C Release --output-on-failure
```

다른 사람형 모델은 [추가 검사 프로그램](../Tests/RigSamples.cpp)으로 점검한다. 원본은 읽기 전용으로 사용한다. 아래 예시는 [Blender 생성 스크립트](../Tests/MakeRigSamples.py)로 여섯 체형을 만들고 해당 폴더를 점검한다. Blender 실행 파일은 PATH에 등록하거나 절대 경로를 쓴다. 스크립트는 같은 이름의 기존 FBX를 덮어쓰지 않는다.

```powershell
cmake --build build --config Release --target LunaFlowRigSamples
blender --background --factory-startup --disable-autoexec --python-exit-code 1 --python LunaFlow/Tests/MakeRigSamples.py -- build/rig-samples
.\\build\\Release\\LunaFlowRigSamples.exe build/rig-samples
```

명령 끝에 검사할 디렉터리를 더 적을 수 있다. 하위 폴더에 있는 FBX와 GLB를 모두 읽으므로 전용 폴더를 쓴다. 이번 비교에는 위 여섯 파일, Vuena의 GLB와 Unity 폴더 각 8개, Khronos GLB 2개, 별도 복장 캐릭터 FBX 1개를 사용했다. 기본 캐릭터는 대상 리그로 쓰며 25개 입력 수에는 포함하지 않았다.

- **원래 스킨이 있는 18개 파일**은 가져온 뼈대로 먼저 검사한다. 162개 동작의 시작부터 끝까지 각각 9개 시각에서 스킨을 평가하고 기본 캐릭터로 옮긴 결과를 11개 시각에서 확인한다.
- **자동 리깅은 25개 파일**에서 검사한다. 원래 뼈가 있으면 기준 자세의 표면을 복사하고 관절 정보를 지운 뒤 실행한다. 팔을 68도씩 올릴 때 반대쪽 몸통과 다리의 이동, 뒤집힌 면, 가장 많이 늘어난 모서리를 살핀다. [면 방향 검사](../Tests/SkinChecks.h)는 원래 법선을 뼈와 함께 회전시켜 실제 면의 방향과 비교한다.
- **점검 동작은 172건, 손발 이동은 344건**이다. 원래 스킨 18개와 재생성한 25개 리그에서 점검 동작 4종, 손발 4곳에 대해 도달 거리 안팎으로 각각 2회씩 평가했다. 손발 위치와 방향, 팔다리 길이를 검사한다.
- **사용성은 입력 재현과 화면 검토로 평가**했다. 관절 찾기, 포즈 드래그와 실행 취소, 점검 동작을 클립으로 추가, 두 관절에 개별 효과 부착, 구간 편집과 취소, 저장과 다시 열기를 차례로 수행한다. 한글·영문 검색, 잘못된 파일과 복수 파일 거절, 저장 확인 취소도 검사한다. 외부 참가자를 모집한 사용성 연구나 실제 작업 시간 측정은 하지 않았다.
