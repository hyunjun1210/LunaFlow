# LunaFlow 홍보 준비

## 공개할 순서

1. 먼저 Unity 6를 쓰는 동료에게 체험판만 전달한다. 옆에서 설명하지 않고 **자기 캐릭터로 손을 움직이고, 원본 Courier를 Unity에서 재생**하는 과정을 지켜본다. 처음 막힌 위치와 걸린 시간을 적는다.
2. Steam 출시 예정 페이지가 실제로 공개되면 30초 트레일러를 YouTube와 상점에 올리고 해당 상점 주소를 게시물에 연결한다. 앱 번호를 모르는 상태에서 주소를 추측하지 않는다.
3. 체험판이 공개된 뒤 15초 세로 영상을 Shorts, Reels와 X에 사용한다. 첫 글에는 가중치, 두 번째 글에는 Unity 재가져오기처럼 서로 다른 과정을 보여 준다.
4. [Unity 커뮤니티](https://unity.com/community), 한국 인디 개발자 커뮤니티, 관련 Discord와 [r/Unity3D](https://www.reddit.com/r/Unity3D/about/rules)에서는 홍보와 상업 링크를 허용하는 게시판 및 요일을 먼저 확인한다. 제작자임을 밝히고 해당 작업에서 받은 피드백에 답한다.
5. itch.io는 별도 체험판 배포와 개선 기록을 유지할 여력이 생겼을 때 추가한다. 같은 버전을 제공하고 두 플랫폼에서 저장 및 내보내기 제한을 똑같이 설명한다.

여러 채널의 결과를 비교하려면 실제 Steam 상점 URL에 채널별 추적값을 붙인다. 예를 들어 YouTube용은 `?utm_source=youtube&utm_medium=video&utm_campaign=courier_demo`를 쓴다. 사용자를 식별할 수 있는 정보는 넣지 않는다. [Steam UTM 통계](https://partner.steamgames.com/doc/marketing/utm_analytics)

## 커뮤니티 소개문

상점 공개와 체험판 설치를 확인한 뒤 아래 문구에 실제 링크를 붙인다. 한국 첫 판매가 9,900원은 가격 승인 후 한국 대상 홍보에만 사용한다.

### 한국어

Unity 6에서 쓸 애니메이션을 만드는 Windows 편집기 LunaFlow를 개발하고 있습니다.

영상에서 로봇의 팔을 올리고 손의 위치를 바꾼 다음 같은 동작을 Unity에서 재생해 봤습니다. 임포터를 설치하고 Assets에 저장하면 다른 동작으로 수정할 때도 같은 파일을 갱신할 수 있습니다.

무료 체험판에서 직접 만든 캐릭터의 리깅과 동작을 확인하고, 기본 로봇을 Unity에서 재생해 볼 수 있습니다. 직접 편집한 내용을 저장하거나 내보내는 기능은 정식판에 있습니다.

특히 다른 체형에서 팔과 옆구리가 같이 늘어나거나 발이 뜨면 알려 주세요. 모델 원본 없이도 파일 형식과 문제가 생긴 동작만 적어 주시면 도움이 됩니다.

### English

I’m building LunaFlow, a Windows animation editor for Unity 6. This clip shows how I checked the shoulder weights, moved a hand with IK and played the result in Unity.

Install the included importer once, then save a .lunaflow file into Assets. Save the same file again to update it. The importer uses Generic animation.

The free demo lets you pose your own character and try the original robot in Unity. Saving or exporting your own edits requires the full version. I’d love feedback on how shoulder weights and foot contact hold up on different character shapes. A description of the model and the motion is enough.

## 세로 영상용 짧은 글

**한국어**

팔을 올릴 때 옆구리까지 따라오나요? LunaFlow에서 스킨 가중치를 살펴보고 손을 움직인 뒤 Unity 6에서 재생해 봤습니다. 무료 체험판으로 내 캐릭터를 테스트하고 샘플 로봇을 Unity로 보내 보세요.

**English**

Check the shoulder weights, move a hand with IK and play the clip in Unity 6. Try your own rig in the free LunaFlow demo and send the sample robot to Unity.

## 체험단이 답하기 쉬운 질문

- 설치 후 첫 동작을 재생하기까지 어디서 멈췄나요?
- 팔을 머리 위로 올릴 때 옷이나 몸통이 같이 늘어났나요?
- Unity 프로젝트를 고르는 단계와 샘플을 씬에 놓는 단계 중 어느 쪽이 어려웠나요?
- 정식판에서만 가능한 기능을 편집 전에 알 수 있었나요?

재현에 필요한 버전, 파일 형식, 선택한 관절과 타임라인 위치만 우선 받는다. API 키, 원본 프로젝트, 재배포 권한이 없는 에셋이 포함된 파일을 받지 않는다.
