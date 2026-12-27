# 모델과 외부 MCP가 편집을 요청하는 과정

[사용법](../README.ko.md) · [설정과 데이터 범위](../../Release/Player/Connections.md)

**설정 > AI 연결**에서 사용하는 방법을 선택한다. 모델 API는 편집기 안에서 요청한다. 외부 MCP는 별도 클라이언트가 이 PC의 편집기와 통신한다. 오프라인 규칙과 내장 도움말에는 두 연결 모두 필요 없다.

## 모델 API

1. `DraftSceneEdit`가 요청과 세션 ID, 리그, 선택, 클립 및 편집 상태를 캡처한다. 편집기 안에 보관하는 전체 검증 문맥과 모델에 전송하는 문맥은 다르다.
2. `CompactScene`에서 동작 목록과 길이, 효과, 뼈 경로, 현재 선택의 자세 및 허용된 명령을 추린다. 메시 정점, 원본 프로젝트 파일, 로컬 원본 경로를 첨부하지 않는다. 요청과 최근 대화, 사용자가 붙인 이름에 민감한 정보가 있을 수 있다.
3. 같은 폴더의 `LunaFlowAgent.exe --request`에 한 줄짜리 요청을 전용 표준 입력으로 전달한다. 키는 실행 인자나 프로젝트에 넣지 않는다. 저장을 선택하면 Windows 자격 증명 관리자를 쓴다.
4. 제공업체에 맞는 요청과 응답 형식은 `AgentBridge/ModelApi.cpp`에서 변환한다. 로컬 서버는 127.0.0.1에서 모델을 찾고 응답을 받는다. 로컬 편집에서는 허용된 명령과 인수에 맞춘 JSON Schema로 답변 형식을 제한하고, 도움말은 일반 텍스트로 요청한다. 호스팅 도구가 외부에 다시 요청하는지는 그 도구의 설정을 확인한다.
5. 응답은 JSON 객체 하나여야 한다. `NormalizeProposal`이 현재 요청의 식별자를 채우고 단계별 인수와 별칭을 검사한다. 최대 64단계이다. `EditPlan::Begin`은 복사본에 전체 단계를 먼저 적용해 본다. 잘못된 대상이나 변경된 리그는 거절한다.
6. 사용자가 원래 요청과 실제 동작, 대상, 값을 검토하고 승인하면 순차 적용한다. 검토 도중 장면이 바뀌면 거절한다. 실행 중 사용자가 바꾸면 남은 단계를 멈춘다. 적용된 변경은 한 번에 되돌릴 수 있다. 동작 및 파티클 대화 기록은 분리된다.

## 외부 MCP

클라이언트는 같은 폴더의 `LunaFlowAgent.exe --mcp`와 stdio로 대화한다. 이 프로그램이 동일한 Windows 사용자와 세션의 편집기에 명명된 파이프로 연결한다. 외부 도구는 연결된 모델의 키를 읽거나 파일에 저장할 수 없다.

- `lunaflow_reference`는 편집 명령과 Unity 안내를 제공한다.
- `lunaflow_get_scene`으로 선택 항목과 현재 `sceneToken`을 읽는다.
- `lunaflow_get_pose`는 선택한 동작의 지정한 시각에서 자세를 반환한다.
- `lunaflow_edit`에 최신 토큰, 요약, 단계 목록을 전달한다. `dryRun: true`는 사전 검사만 한다. 실제 편집은 검토 창에서 승인한 뒤에만 적용한다. 장면 또는 선택이 바뀌면 새로 요청한다.
- `lunaflow_edit_status`는 직전 제안의 editId를 사용한다. `pending_review` 상태에는 실제 변경이 없다.

## 요청 예시

“선택한 동작을 복제하고 복사본을 1.5초로 줄인 뒤 미리 보기”에 해당하는 단계다. 외부 MCP에서는 현재 sceneToken을 추가한다. 모델이 생성한 요청에는 키나 세션 정보를 직접 넣지 않는다.

```json
{
  "summary": "원본을 유지하고 짧은 인사를 만든다.",
  "steps": [
    {"operation": "duplicate_motion", "targetRef": "selectedClip", "resultRef": "copy", "arguments": {"name": "짧은 인사"}},
    {"operation": "retime_motion", "targetRef": "copy", "arguments": {"duration": 1.5}},
    {"operation": "preview_motion", "targetRef": "copy", "arguments": {"play": true}}
  ]
}
```

`targetRef`는 selectedClip, selectedBone, selectedEffect, 실제 ID, 뼈 경로, 앞 단계의 별칭 중 하나다. 인수는 `arguments` 객체로 작성한다. 기존 모델 응답의 `argumentsJson` 문자열도 단독으로 쓸 수 있다. 외부 MCP에서는 객체 형식만 쓴다.

## 명령과 인자

| 명령 | 인자(`arguments`) | 효과 |
|---|---|---|
| `create_motion` | `{name, duration: 0.05–3600}` | 빈 새 동작 |
| `create_sword_swing` | `{name, duration: 0.2–30, side: "right"/"left"}` (기본 1.2초, 오른쪽) | 가드 → 와인드업 → 내딛으며 베기 → 회복의 **전신** 검 휘두르기 새 동작 |
| `duplicate_motion` | `{name}` | 동작 복제(원본 보존) |
| `rename_motion` | `{name}` | 이름 변경 |
| `retime_motion` | `{duration}` | 재생 길이 변경 |
| `set_loop` | `{loop: true/false}` | 반복 재생 설정 |
| `set_bone_key` | `{bonePath, time, transform: {translation, rotation[xyzw], scale}}` | 한 뼈의 로컬 변환 키 |
| `rotate_bone_key` | `{bonePath, time, rotationDegrees: [x,y,z]}` (각 ±360) | 그 시각의 회전에 뼈 로컬 각도 차이를 더함 |
| `aim_bone_key` | `{bonePath, childBonePath, time, direction: [오른쪽,위,앞], space: "character"/"world"}` | 뼈 → 하위 뼈 축을 지정 방향으로 최소 회전 정렬 |
| `create_particles` | `{preset, name, clipRef, bonePath, color, particles:{…}, offset, start, end, size, intensity}` | 뼈에 붙는 새 파티클 효과 |
| `update_particles` | 생성과 같은 부분 인자 | 기존 효과의 지정한 값만 변경 |
| `attach_effect` | `{bonePath, clipRef}` | 효과를 다른 뼈·동작에 연결 |
| `preview_motion` | `{time, play: true}` | 데이터 변경 없이 재생 위치 이동·재생 |

파티클 값 범위: `rate` 0–2000, `lifetime` 0.05–20, `speed` 0–50, `startSize` 0.001–10, `endSize` 0–10, `radius` 0–20, `angle` 0–90, `gravity` −5–5, `burst` 0–4096, 색 성분 0–1.
`preset`은 `custom`, `fire`, `smoke`, `magic`, `snow`, `rain`, `explosion` 중 하나다.

## 검사 위치

- `LunaFlow/Tests/ConnectionTests.cpp`에서 여섯 제공업체의 메시지 변환과 파이프, 검토 및 되돌리기를 확인한다.
- `LunaFlow/Tests/WorkerTests.py`에서 모의 로컬 서버를 사용해 실제 프로세스와 표준 입출력을 검사한다.
- `LunaFlow/Tests/McpSdk.cjs`는 별도 공식 SDK와 연결해 도구 다섯 개를 확인한다.
- `LunaFlow/Tests/CoreTests.cpp`와 `LunaFlow-VFXAgent/Tests/VfxAgentTests.cpp`에서 단계별 허용 범위와 사용자 편집 보존을 확인한다.
