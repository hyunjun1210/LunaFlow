# LunaFlow 0.2.0 출시 준비

이 폴더는 팀 내부 검토용이다. 정식판과 체험판을 함께 담고 있으므로 통째로 공개하지 않는다. Steamworks에 접속하거나 가격을 전송하는 기능은 없다.

## 가격과 순서

| 항목 | 결정 |
| --- | --- |
| 플랫폼 | Steam 우선, Windows x64 |
| 제품 유형 | Software / Animation & Modeling |
| 한국 정식판 | 기본가 9,900원 · 첫 판매가 9,900원 · 출시 할인 없음 |
| 무료 체험판 | 원본 Courier를 Unity 6로 복사 가능 |
| 해외 가격 | 미정. 판매할 국가별 통화와 권장가를 검토하고 별도로 입력 |
| 언어 | 기본 영어, 한국어 인터페이스와 도움말 지원 |

가격의 원본은 [Launch.json](Launch.json)이다. Steam의 한국 원화 칸에 9,900원을 입력하고 출시 할인을 걸지 않는다. 다른 통화에 원화 숫자를 복사하지 않는다. 판매 대상별 설정은 [Steam 가격 안내](https://partner.steamgames.com/doc/store/pricing)를 확인한다.

이미 결제한 Steam Direct 등록비가 어느 앱에 연결됐는지 확인한다. 애니메이션 제작 도구는 Steam이 검토하는 소프트웨어 분야에 해당한다. 초기 제품에는 등록비 결제 후 21일의 대기 기간과 최소 2주의 공개 출시 예정 페이지 요건이 있다. 실제 가능일은 Steamworks의 앱별 출시 체크리스트에서 확인한다. [Steam 등록 안내](https://partner.steamgames.com/doc/gettingstarted/onboarding)와 [출시 예정 페이지](https://partner.steamgames.com/doc/store/coming_soon)

## 공개 전 확인할 일

1. **개인 API 키 사용 방식을 Valve에 먼저 문의한다.** 유료 외부 실시간 생성 서비스에는 Steam의 접근 및 결제 규정이 있다. 사용자가 자체 계약한 키를 연결하는 제작 도구나 사용자가 설정한 MCP에 대한 판단은 문서만으로 확정하기 어렵다. [문의문](Valve-question.en.txt)을 사용해 확인한다. 필요하면 빌드, 제품 설명, 트레일러, 설문을 함께 수정한다. [Steam 콘텐츠 설문](https://partner.steamgames.com/doc/gettingstarted/contentsurvey)
2. **배포 권한을 팀에서 확인한다.** 기존 팀 캐릭터 FBX와 텍스처, 외부 검사 모델, 웹캠 모델은 배포 대상에서 제외했다. 새 로봇 Courier를 코드로 구성하고 동작과 효과를 제작했다. 트레일러에는 생성형 도구로 만든 음악이 들어 있다. 제품명, 아이콘, 리소스, 제공하는 Unity 런타임의 고객 사용 조건과 음악의 상업 이용 조건을 확인한다. 구매자가 Unity 게임에 어떤 파일을 포함할 수 있는지 팀의 라이선스에 명시한다.
3. **지원과 개인정보 항목을 채운다.** 퍼블리셔 이름, 지원 이메일이나 지원 페이지, 계정에 필요한 세금과 은행 정보, 적용되는 지역별 서류와 제품 이용 조건을 확인한다. 선택한 외부 업체에 프롬프트와 장면 일부가 전달될 수 있다. 배포본 안의 Connections.md를 참고한다. 계정 정보와 키는 이 자료에 기록하지 않는다.
4. **별도 PC에서 테스트한다.** 실행 파일은 디지털 서명이 없다. 서명할 경우 파일을 바꾼 뒤 ZIP과 해시를 다시 만들고 검증한다. 다른 Windows 기기와 일반 사용자 계정에서 첫 실행, 한글 경로, 저장과 재열기, Unity 6 재가져오기, 유료판과 체험판의 기능 차이를 확인한다. 실제 사용을 광고할 모델 공급자와 로컬 서버도 출시 전에 한 번씩 확인한다.
5. **제품 소개와 체험판으로 반응을 본다.** 상점 심사와 정책 확인 후 출시 예정 페이지를 열고, 체험판에서 사용자가 자신의 파일을 불러와 편집하고 원본 샘플을 Unity에 복사할 수 있는지 본다. 반응과 오류를 반영한 뒤 출시한다. [Steam 검토 절차](https://partner.steamgames.com/doc/store/review_process)

## 등록할 자료

| Steamworks 입력 위치 | 폴더나 파일 |
| --- | --- |
| 정식판 설명 | [영문](Store.en.txt) · [한국어](Store.ko.txt). 짧은 설명과 본문을 각 입력란에 분리 |
| 체험판 설명 | [영문 및 한국어](Demo.txt). 체험판 전용 상점 페이지가 필요한 경우 사용 |
| 심사자 안내와 생성형 AI 설문 초안 | [Review.en.txt](Review.en.txt). 업로드할 빌드 기준으로 최종 확인 |
| 상점 이미지 | Store 안에서 Header, Small, Main, Vertical, Background를 파일명과 일치하는 슬롯에 등록 |
| 라이브러리 | Library 안의 Capsule, Header, Hero, Logo. 글자가 없는 Hero에 별도 Logo 위치 조정 |
| 아이콘 | Icons 안의 184px JPG, 256px PNG와 ICO. 각 입력란이 안내하는 형식 선택 |
| 스크린샷 | Screenshots/english와 Screenshots/koreana에서 같은 번호끼리 연결. 01부터 06까지 실제 화면 |
| 트레일러 | Trailers의 30초 MP4 및 같은 언어의 Poster. 대표 영상은 영어, 한국어는 대응 영상으로 지정 |
| 외부 홍보 | Social 안의 15초 세로 MP4와 공유 이미지. [게시 계획](Promotion.ko.md) 참고 |
| 내부 검토 | Review/Artwork.png와 검증 파일. 상점 스크린샷으로 등록하지 않는다 |

[상점 이미지 규격](https://partner.steamgames.com/doc/store/assets/standard)과 [라이브러리 규격](https://partner.steamgames.com/doc/store/assets/libraryassets), [영상 규격](https://partner.steamgames.com/doc/store/trailer)을 업로드 직전에 대조한다. 영상 변환이 끝났는지 확인하고 각 언어로 미리 본다. 인증이나 제휴를 암시하지 않는다. 영상 속 우주 배경과 조명은 시연용이다.

## 배포 파일

- Builds/LunaFlow-Windows.zip 안의 LunaFlow-Windows 폴더를 정식판 콘텐츠 루트로 사용한다. 시작 파일은 LunaFlow.exe이다.
- Builds/LunaFlow-Demo-Windows.zip 안의 LunaFlow-Demo-Windows 폴더를 체험판 전용 콘텐츠 루트로 사용한다. 시작 파일은 LunaFlowDemo.exe이다.
- 각각의 하위 폴더를 전부 보존한다. LunaFlowAgent.exe는 두 버전에 공통인 보조 프로그램이다. 설치 폴더에 개발용 빌드, 사용자 설정이나 키를 추가하지 않는다.
- 체험판 앱을 정식판과 연결하고 별도의 App ID, Depot ID, 패키지 연결을 확인한다. 체험판 계정으로 정식판 파일을 내려받을 수 없는지 검사한다. [Steam 체험판 문서](https://partner.steamgames.com/doc/store/application/demos)

## 업로드 전 로컬 미리보기

출시 키트의 압축을 풀고 Builds 안의 두 ZIP도 각각 같은 Builds 폴더에 푼다. 같은 이름의 폴더가 이미 있으면 폴더를 중복 생성하지 않는다. 키트 루트에서 PowerShell을 열고 아래 두 명령에 실제 앱과 콘텐츠 저장소 번호를 입력한다. 번호는 실행 중에 묻는다.

```powershell
.\Publishing\New-SteamPreview.ps1 -Edition full -Builds .\Builds -Output .\Preview
.\Publishing\New-SteamPreview.ps1 -Edition demo -Builds .\Builds -Output .\Preview
```

[스크립트](New-SteamPreview.ps1)는 ZIP과 파일별 해시를 비교하고 미리보기 전용 VDF를 만든다. 앱이나 콘텐츠 저장소 번호의 소유권은 확인할 수 없다. Preview 값은 1이며 자동 공개나 업로드 명령이 없다. SteamPipe에서 내용과 경로를 검토한 후 배포 담당자가 정식 빌드를 별도로 진행한다. [SteamPipe 문서](https://partner.steamgames.com/doc/sdk/uploading)
