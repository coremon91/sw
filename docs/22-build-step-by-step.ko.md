# SW를 직접 수정하고 빌드하는 방법

## 1. 먼저 뜻부터 알아보기

- **소스 코드**는 프로그램을 만드는 설계도입니다. 주로 `native` 폴더 안에 있습니다.
- **빌드**는 설계도를 컴퓨터가 실행할 수 있는 `.exe`로 만드는 작업입니다.
- **테스트**는 만든 프로그램이 예상대로 작동하는지 확인하는 작업입니다.
- **배포 폴더**는 실행 파일과 필요한 DLL을 함께 넣은 완성 상자입니다. `dist`에 만들어집니다.
- **Git 커밋**은 설계도의 저장 지점입니다. **push**는 그 저장 지점을 GitHub로 보내는 것입니다.

코드를 수정해도 이미 있는 exe가 자동으로 바뀌지는 않습니다. 수정 후 다시 빌드해야 합니다.

## 2. 앞으로 사용할 폴더

현재 PC에서는 `C:\Users\SW\Desktop\switcher\project`를 개발 폴더로 사용합니다.

```text
switcher/
  project/              실제 개발 작업은 여기서
    .git/               Git 기록 — 직접 수정하지 않기
    native/             C++ 프로그램 코드
    tests/              자동 테스트
    scripts/            빌드·실행 도우미
    docs/               설명서
    .deps/              Qt, FFmpeg, CUDA 재료
    .tools/             CMake 등 도구
    vendor-sdk/         AJA SDK
    build/              컴파일 중간 결과
    dist/               실행용 완성 폴더
    local-qa/           이 PC의 검사 기록
  archive/              보존한 예전 버전과 옛 빌드
```

이제 일반 빌드는 `archive`의 옛 버전 폴더를 참조하지 않습니다. 다만 Visual Studio, Windows SDK, Visual C++ 런타임, NVIDIA·DeckLink·AJA 드라이버는 PC에 설치되어 있어야 합니다. 폴더만 다른 PC에 복사한다고 이 설치 항목까지 함께 옮겨지는 것은 아닙니다.

프로그램 설정은 Windows 레지스트리, 실행 로그는 `%LOCALAPPDATA%\SW\Switcher-0.7\logs`에 남습니다. 사용자가 선택한 영상 파일과 별도 플레이어 경로도 외부에 있을 수 있습니다. 이번 정리는 이 설정·영상 경로를 바꾸지 않습니다.

## 3. 명령을 입력할 창 열기

Windows 시작 메뉴에서 **PowerShell**을 찾아 실행합니다. 일반 사용자 권한으로 시작하면 됩니다.
다음 줄을 붙여 넣고 Enter를 누릅니다.

```powershell
cd "C:\Users\SW\Desktop\switcher\project"
```

`cd`는 작업할 폴더로 이동한다는 뜻입니다. 아래 명령은 모두 이 폴더에서 실행합니다. 코드 상자의 내용만 복사하세요.

## 4. 준비물 확인 — 처음에는 이것부터

```powershell
.\scripts\build.ps1 -CheckOnly
```

`Dependency check passed`가 나오면 필요한 경로를 찾았다는 뜻입니다. 아직 프로그램을 만들거나 테스트한 것은 아닙니다.
`Required file/folder missing`이 나오면 뒤에 적힌 파일이 없으니 그 경로부터 확인합니다.
스크립트 실행 정책이나 앱 제어가 막는다면 오류 문구를 보관하고 관리자에게 승인된 실행 방법을 요청합니다. 이 안내서는 보안 정책을 끄거나 우회하지 않습니다.

## 5. 수정 전에 Git 저장 상태 확인

```powershell
git status
git branch --show-current
```

변경 파일이 있다면 자신의 작업인지 먼저 확인합니다. 현재 소스는 0.8.0 단축키·콘솔 화면 후보입니다. 설정 → 단축키 기능은 구현되었으며 방송용 실기 검증 완료 여부는 별도 검증 기록을 확인하세요.

새로운 0.8 작업을 시작할 준비가 되면, 아래 명령을 **한 번만** 실행해 현재 작업에서 새 가지를 만듭니다.

```powershell
git switch -c codex/v0.8-shortcuts
```

이미 그 브랜치가 있으면 새로 만들지 말고 `git switch codex/v0.8-shortcuts`를 사용합니다. 현재 파일이 변경된 상태에서 브랜치를 바꾸다 오류가 나면 강제로 초기화하지 않습니다.

## 6. 코드 수정 후 저장

편집기로 필요한 코드를 바꾼 뒤 Ctrl+S로 저장합니다. `build`나 `dist` 안의 파일은 수정 대상이 아닙니다.

예를 들어 0.8에서 요청한 기본키는 Q/W/E/R=PVW 입력 1~4, A=CUT, S=PGM CG ON, D=PGM CG OFF, F=PVW DVE 토글입니다. 이 기본키는 현재 코드에 구현되어 있으며 설정 → 단축키에서 변경할 수 있습니다.

## 7. 버전 번호 바꾸기

0.8 기능을 구현하고 0.8.0으로 표시할 때 실행합니다.

```powershell
.\scripts\set-version.ps1 -Version 0.8.0
```

이 명령은 CMake, 앱 버전, 화면 표시, Windows 실행 파일 버전 정보를 함께 바꿉니다. **번호만 바뀌며 새 기능이 자동으로 생기지는 않습니다.** 이후 작은 수정은 0.8.1, 0.8.2처럼 올릴 수 있습니다.

## 8. 프로그램 만들기 — 평소에는 이 명령 하나

```powershell
.\scripts\build.ps1
```

이 명령이 순서대로 하는 일은 다음과 같습니다.

1. 준비물과 Visual Studio 확인.
2. 현재 버전용 `build/<버전>` 구성.
3. Release 실행 파일 컴파일.
4. 자동 테스트 실행. 실패하면 여기서 중단.
5. 날짜와 시간을 붙인 새 `dist/SW-<버전>-<날짜>-<시간>`에 DLL·Qt·라이선스·문서 배포.
6. GUI 자체 검사. 실패하면 성공 기록을 남기지 않음.
7. 모두 통과하면 `Ready:` 뒤에 실행 파일 위치 표시.

처음에는 시간이 더 걸릴 수 있습니다. 끝날 때까지 PowerShell 창을 닫지 마세요. 기존 버전의 배포 폴더는 덮어쓰지 않습니다.

오류가 보이면 맨 마지막 몇 줄을 먼저 읽으세요. `warning`은 경고일 수 있지만 `error`, `failed`, `Not Run`이 있으면 정상 완료로 판단하지 않습니다. 현재 PC의 앱 제어 정책은 과거 0.7.5 실행을 차단한 이력이 있습니다. 이런 경우 빌드와 실행 허용은 별개 문제입니다.

기술적으로 컴파일만 확인해야 할 때는 아래 명령도 있습니다.

```powershell
.\scripts\build.ps1 -CompileOnly
```

이 명령은 테스트와 실행용 배포를 하지 않습니다. `Compilation finished`는 방송에 사용할 준비가 끝났다는 뜻이 아닙니다. 일반적인 사용은 옵션 없는 빌드 명령을 사용하세요.

## 9. 방금 성공한 프로그램 실행

```powershell
.\scripts\run.ps1
```

자동 검사까지 모두 통과한 마지막 빌드만 찾아 실행합니다. 성공한 빌드 기록이 없으면 오류를 내며, 예전 exe로 몰래 대신 실행하지 않습니다.
또는 `Ready:`에 표시된 폴더에서 `sw_switcher.exe`를 직접 실행할 수 있습니다. **exe만 따로 옮기지 말고 DLL 등이 들어 있는 배포 폴더 전체를 함께 보관하세요.**

이 스크립트는 별도 UHD 플레이어 패키지나 사용자의 영상 파일까지 자동으로 포함하지 않습니다.

## 10. 실제 방송 입출력 검증

자동 테스트가 통과해도 실제 카드와 CG를 확인해야 합니다. 테스트 가능한 시간에 같은 입출력·CG·미리보기 설정으로 다음을 비교합니다.

1. SW가 맨 앞에 있을 때.
2. 다른 창이 일부만 가릴 때.
3. 다른 창이 완전히 가릴 때.
4. SW를 최소화했을 때.

각 상태에서 전환 직후 3초를 제외하고 약 30초 이상 측정합니다. 로그의 마감 초과·드롭 증가와 외부 SDI 모니터의 스크롤 움직임을 확인하고, 끝나면 창과 설정을 복원합니다. 미실행 검사는 통과로 기록하지 않습니다.

## 11. GitHub에 수정 내용 보관

```powershell
git diff
git status
```

무엇이 바뀌었는지 확인한 뒤, 실제 수정한 파일만 지정합니다. 예시는 다음과 같습니다.

```powershell
git add native/window.cpp native/main.cpp native/version.rc CMakeLists.txt
git commit -m "Implement configurable shortcuts for 0.8.0"
git push -u origin codex/v0.8-shortcuts
```

다른 파일도 바꿨다면 해당 경로를 추가합니다. `.deps`, `.tools`, SDK, 영상, 로그, `build`, `dist`를 강제로 Git에 넣지 않습니다.
`Author identity unknown`이면 자신의 Git 이름·이메일을 이 저장소에 설정해야 합니다. 다른 사람의 이름을 임의로 사용하지 마세요. 인증 오류는 GitHub 로그인/접근 권한을 확인합니다. push 성공을 확인한 뒤에만 GitHub에 반영됐다고 판단합니다.

## 기억할 순서

**폴더 이동 → 코드 수정·저장 → 필요하면 버전 변경 → 빌드 → 실행 → 실제 4상태 검증 → Git 저장·업로드**.
