# SecureShardStorage (SSStorage)

[简体中文](README.md) | [繁體中文](README.zh-TW.md) | [English](README.en.md) | [Français](README.fr.md) | [Deutsch](README.de.md) | [日本語](README.ja.md) | [한국어](README.ko.md) | [Português](README.pt.md) | [Русский](README.ru.md) | [Español](README.es.md)

[![Version](https://img.shields.io/badge/version-0.5.1-blue.svg)](https://github.com/bg2foa/SecureShardStorage/releases)
[![Platform](https://img.shields.io/badge/platform-Windows%20x64%20%2F%20x86-lightgrey.svg)](#)
[![Language](https://img.shields.io/badge/language-C%2B%2B17-00599C.svg)](#)
[![License](https://img.shields.io/badge/license-GPL--3.0-blue.svg)](LICENSE)

**SecureShardStorage(SSStorage)**는 Windows용 미니멀 흑백 플랫 디자인의 파일 분할, 압축, 선택적 암호화 및 Reed-Solomon 오류 복원 도구입니다. 네이티브 C++17과 Win32 API로 정적 링크되어 외부 런타임 의존성 없이 단일 실행 파일로 동작하며, 실시간 언어 전환을 지원하는 모노크롬 플랫 GUI(시스템 설정 및 10개 언어:简体中文, 繁體中文, English, Français, Deutsch, 日本語, 한국어, Português, Русский, Español), 7-Zip 스타일의 전역 Windows 우클릭 메뉴(설치 버전), 그리고 스크립트 자동화용 CLI를 함께 제공합니다.

---

## 주요 기능

- **엔드투엔드 보안 분할 파이프라인**: `파일 / 폴더 → TAR 패키징 → 압축 → 선택적 암호화 → CSX-AONT(전부 아니면 전무) 변환 → GF(2^8) Cauchy Reed-Solomon K-of-N 분할`
- **외부 라이브러리 없는 네이티브 고압축**: Windows 기본 `cabinet.dll`을 직접 호출하며 **표준(MSZIP / DEFLATE)**, **고속(XPRESS-Huffman)**, **최대(LZMS)**, **압축 없음(TAR만)** 지원
- **유연한 암호화 모드**:
  - **암호화 없음**: CSX-AONT 및 Reed-Solomon 분할만 수행
  - **비밀번호 암호화**: **RFC 9106** 공식 테스트 벡터로 검증된 순수 C++17 **Argon2id**(빠름 / 표준 / 높음 3단계 프리셋) + Windows CNG 하드웨어 가속 **AES-256-GCM**(아카이브 메타데이터를 AAD로 바인딩)
  - **단일 키 파일(`*.ssskey`)**: CSPRNG로 생성한 256비트 AES 키를 128비트 Key Set UUID에 바인딩
  - **분할 키 파일(`*.ssskey.001` ~ `*.ssskey.064`, 2~64개)**: 독립 유한체 $GF(2^8)$(다항식 `0x11B`) 기반 **Shamir 비밀 공유**. 주 데이터와 독립적으로 임계값 $K_k$-of-$N_k$ 설정 가능하며 독립 키 복원 및 폴더 무결성 검증 지원
- **단일 샤드 4 GB 초과 보호**: 디스크에 쓰기 전 단일 샤드 크기를 자동 검사하여 4 GB를 초과하면 사용자 확인 창 표시(CLI에서는 대화형 확인 또는 `-y / --yes`)
- **지능형 자동 검색 및 내결함성 복원**:
  - 같은 폴더의 `*.sss` 샤드를 128비트 Archive UUID 기준으로 자동 그룹화하며, 다중 그룹 공존·폴더 간 선택·손상 샤드 자동 건너뛰기·SHA-256 무결성 검증 지원
  - TAR 추출 시 Zip-Slip 경로 탐색 차단 및 인증된 내부 SHA-256 검증 내장
- **두 가지 배포 형태(네이티브 정적 빌드 x64 / x86)**:
  - **설치 버전(`SSStorage-Setup-x64.exe` / `SSStorage-Setup-x86.exe`)**: 기본 `C:\Program Files\bg2foa-tools\SecureShardStorage`(32비트는 `Program Files (x86)\bg2foa-tools\SecureShardStorage`; 찾아보기로 사용자 지정 폴더를 선택하면 자동으로 `\bg2foa-tools\SecureShardStorage`를 붙이고, 입력창에 직접 입력한 경로는 변경 없이 그대로 설치)에 설치하며, 설치 프로그램과 제거 프로그램이 10개 언어로 현지화되어 기본적으로 Windows 시스템 UI 언어를 자동으로 따릅니다(수동 언어 전환 버튼 없음). 설치 완료 후 자동 종료되며 Windows 계층형 우클릭 메뉴 **`SecureShardStorage`** 등록(파일·폴더·폴더 배경 하위 메뉴에 **샤드 만들기**, **파일 복원 시작**, **키 복원 시작** 바로가기를 제공하며 선택한 경로를 1단계에 가져와 같은 폴더를 자동 검색합니다. `.sss` / `.ssskey` / `.ssskey.*`는 더블클릭 열기 및 검증/복원 바로가기 지원), **설치 버전에서 UI 언어 변경 시 `HKCU\Software\Classes\...`를 통해 UAC 승인 없이 우클릭 메뉴 10개 언어를 자동 동기화하고 탐색기를 즉시 갱신**하며, 제거 안내가 시스템 언어로 현지화된 표준 제거 프로그램(HKLM·HKCU 레지스트리 및 바로가기 동시 정리) 포함
  - **포터블 버전(`SSStorage-x64.exe` / `SSStorage-x86.exe`)**: 아키텍처 표시가 포함된 단일 실행 파일(우클릭 메뉴 등록 없음)
- **미니멀 플랫 GUI, 10개 언어 및 완전한 CLI**: 흑백 중심에 블루/레드 포인트를 준 2:3 세로 Win32 인터페이스(드래그 앤 드롭 지원, 시스템 설정 및 10개 언어 실시간 전환)와 `split` / `restore` / `verify` / `keygen` / `key-restore` 하위 명령 내장

---

## 작동 원리 및 보안 모델

단순히 파일을 여러 조각으로 자르는 것이 아니라, SSStorage는 **안전한 아카이빙, 압축, 선택적 암호화, 전부 아니면 전무(AONT) 변환, 삭제 부호 분할**을 하나의 파이프라인으로 연결합니다.

```text
파일 / 폴더
  ──► 1. 안전한 TAR 패키징 ──► 2. 네이티브 압축 ──► 3. 선택적 암호화
  ──► 4. CSX-AONT 변환 ──► 5. Cauchy Reed-Solomon (K-of-N) 분할
```

### 1. 먼저 패키징한 뒤 압축(TAR + `cabinet.dll`)
- **단일 스트림 효율성**: 단일 대용량 파일이든 다층 폴더이든 먼저 결정적 TAR 바이트 스트림으로 묶은 뒤 전체를 압축하므로 샤드 경계에서 압축 문맥이 끊어지지 않습니다.
- **변조 및 Zip-Slip 방어**: 추출 전 TAR 스트림의 내부 SHA-256 다이제스트를 인증 검증하고 절대 경로 및 `..` 경로 탐색 항목을 엄격히 차단합니다.

### 2. 암호화 및 키 보호 방식
- **비밀번호(Argon2id + AES-256-GCM)**: 비밀번호를 직접 키로 쓰지 않고 RFC 9106 검증을 거친 **Argon2id**(빠름 `16 MB, t=2, p=2`, 표준 `64 MB, t=3, p=2`, 높음 `256 MB, t=4, p=2`)로 256비트 키를 유도한 뒤 Windows CNG **AES-256-GCM**으로 헤더 메타데이터를 **AAD**에 묶어 암호화합니다.
- **단일 키 파일(`*.ssskey`)**: OS CSPRNG에서 직접 256비트 AES 키를 생성해 128비트 Key Set UUID에 바인딩합니다. 데이터 샤드와 분리 보관하기에 적합합니다.
- **분할 키 파일(Shamir 비밀 공유, $K_k$-of-$N_k$)**: 독립 유한체 $GF(2^8)$(`0x11B`)에서 마스터 키를 최대 64개 조각으로 나눕니다. 임의의 $\ge K_k$개 조각으로 원본 키를 손실 없이 복원할 수 있으며, $K_k$개 미만일 때는 정보이론적으로 키에 관한 어떠한 정보도 노출되지 않습니다.

### 3. 분할 전 CSX-AONT(전부 아니면 전무)가 필요한 이유
- 일반 Reed-Solomon 분할만으로는 각 샤드에 원본 데이터의 국소 조각이 남아, 일부 샤드를 입수한 공격자가 헤더나 텍스트 일부를 엿볼 수 있습니다.
- **CSX-AONT**는 $GF(2^8)$에서 연쇄 피드백과 SHA-256 꼬리 블록을 포함한 가역 혼합 변환을 수행합니다. 각 단계가 이전 블록에 의존하므로 **유효 샤드가 단 1개만 부족해도($K-1$) 역변환이 연쇄 붕괴하여 임계값 미만에서는 유용한 데이터를 전혀 추출할 수 없습니다**.

### 4. Cauchy Reed-Solomon $K$-of-$N$ 분할과 내결함성
- CSX-AONT 출력을 $K$개의 동일 크기 블록으로 나눈 뒤, $GF(2^8)$(`0x11D`) 위의 $K \times N$ **Cauchy 행렬**로 $N$개의 샤드(`.sss.001` ~ `.sss.NNN`)를 생성합니다(앞의 $K$개는 체계적 데이터 블록, 나머지 $N-K$개는 선형 패리티 블록).
- **임의의 $K$개로 완전 복원**: 온전한 샤드가 $K$개 이상 남아 있으면 선형 방정식을 풀어 원본을 손실 없이 복원하며 최대 $N-K$개의 유실·손상을 견딥니다.
- **손상 샤드 자동 건너뛰기**: 모든 샤드 끝에 독립적인 32바이트 SHA-256 트레일러가 있어 검증에 실패한 손상 샤드를 자동으로 제외하고 복원합니다.
- **공간 및 단일 샤드 크기**: 압축·암호화된 페이로드가 $S$바이트일 때:
  - 총 저장 공간은 약 $\frac{N}{K} \cdot S$입니다(예: `3 / 5`는 약 1.67배, 2개 손실 허용; `4 / 7`은 약 1.75배, 3개 손실 허용).
  - 단일 샤드 크기는 약 $\frac{S}{K} + \text{헤더/트레일러}$로, **$K$를 높이면 개별 샤드 크기가 작아지고**, $K$를 낮추면 개별 샤드와 복원 시 메모리 사용량이 커집니다.

### 5. 데이터 $K$와 키 $K_k$의 이중 임계값
분할 키 파일 사용 시 데이터와 키가 독립된 임계값을 가집니다.
- **물리적·논리적 분리**: 데이터 샤드 $K$개를 모두 모아도 키 샤드 $K_k$개가 없으면 복호화할 수 없으며, 키 샤드 자체에는 사용자 데이터가 전혀 없습니다.
- **두 가지 복원 경로**:
  1. **키 독립 복원**: **키 복원** 탭에서 `.ssskey.*` 샤드로 완전한 `.ssskey`를 먼저 복원(여러 아카이브에 재사용 가능).
  2. **원스텝 파일 복원**: **파일 복원** 탭에서 `.ssskey.*` 폴더를 지정하면 메모리에서 키를 복원해 곧바로 복호화하고, 복원된 `.ssskey`도 출력 폴더에 자동 저장합니다.

---

## 파일 형식

| 파일 유형 | 확장자 | 설명 |
| :--- | :--- | :--- |
| 데이터 샤드 | `<이름>.sss.001` ~ `<이름>.sss.255` | 128B 고정 헤더(형식 버전, 128비트 Archive UUID, $K/N$, Nonce, KDF 매개변수, UTF-8 이름) + RS 페이로드 + 32B SHA-256 트레일러 |
| 단일 키 파일 | `<이름>.ssskey` | 64B 고정 헤더(Key Set UUID, 레이블) + 32B AES 키 + SHA-256 체크섬 |
| 키 샤드 | `<이름>.ssskey.001` ~ `<이름>.ssskey.064` | 64B 고정 헤더(Key Set UUID, $K_k / N_k$(`2 ~ 64`), 번호 `share_x`) + 32B Shamir 지분 + SHA-256 체크섬 |

> **참고**: 데이터 분할은 자체 $GF(2^8)$ Cauchy Reed-Solomon 형식(`0x11D`)을, CSX-AONT와 Shamir 키 공유는 AES 기약 다항식(`0x11B`)을 사용합니다. 타사 분할 도구와는 호환되지 않습니다. 분할 키로 암호화된 아카이브를 복원하려면 데이터 임계값 $K$와 키 임계값 $K_k$를 모두 충족해야 합니다.

---

## 프로젝트 구조

```text
SecureShardStorage/
├── build.ps1                 # 테스트 및 x64/x86 빌드 스크립트
├── LICENSE                   # 라이선스 (GPL-3.0)
├── README.md                 # 중국어 간체 문서 (기본)
├── README.zh-TW.md           # 중국어 번체 문서
├── README.en.md              # 영어 문서
├── README.fr.md              # 프랑스어 문서
├── README.de.md              # 독일어 문서
├── README.ja.md              # 일본어 문서
├── README.ko.md              # 한국어 문서
├── README.pt.md              # 포르투갈어 문서
├── README.ru.md              # 러시아어 문서
├── README.es.md              # 스페인어 문서
├── .gitignore                # Git 제외 규칙
├── src/
│   ├── main.cpp              # 진입점 (GUI / CLI / 설치 처리)
│   ├── core/                 # 핵심 엔진 (compress / crypto / gf256 / shard / format / pipeline)
│   ├── gui/                  # 플랫 Win32 UI (app / dialogs / i18n / theme)
│   ├── cli/                  # CLI 하위 명령 (split / restore / verify / keygen / key-restore)
│   ├── shell/                # HKLM/HKCU 우클릭 메뉴 등록 및 10개 언어 자동 동기화 (설치 버전 전용)
│   ├── setup/                # 자체 압축 설치·제거 프로그램 및 10개 언어 리소스 (setup / setup_i18n / uninstall)
│   ├── tools/                # 설치 패키지 압축 도구 (pack_payload)
│   └── res/                  # 아이콘, 매니페스트 및 버전 리소스 (.rc)
├── tests/
│   └── test_core.cpp         # 단위 테스트 및 E2E 통합 테스트
└── build/
    ├── x64/                  # 64비트 산출물 (SSStorage-x64.exe / SSStorage-Setup-x64.exe)
    └── x86/                  # 32비트 산출물 (SSStorage-x86.exe / SSStorage-Setup-x86.exe)
```

---

## 빌드 및 테스트

### 요구 사항

- Windows 10 / Windows 11
- **LLVM-MinGW (UCRT)** 툴체인 (`x86_64-w64-mingw32-clang++.exe`, `i686-w64-mingw32-clang++.exe`, `windres`, `llvm-readobj`)
  - WinGet으로 `MartinStorsjo.LLVM-MinGW.UCRT`를 설치하거나 환경 변수 `LLVM_MINGW_BIN`에 `bin` 경로 지정

### 빌드 명령

PowerShell에서 실행합니다:

```powershell
# 단위·E2E 테스트 실행 후 x64/x86 포터블 및 설치 파일 빌드
.\build.ps1

# 테스트를 건너뛰고 빠르게 다시 빌드
.\build.ps1 -SkipTests
```

결과물은 `build/x64/`와 `build/x86/`에 생성됩니다:
- `SSStorage-Setup-x64.exe` / `SSStorage-Setup-x86.exe`: 자체 압축 설치 프로그램(기본 `C:\Program Files\bg2foa-tools\SecureShardStorage`에 설치, 설치·제거 프로그램 10개 언어 현지화 및 Windows 시스템 UI 언어 자동 적용, `/S` 자동 설치 및 `/D=<경로>` 지원)
- `SSStorage-x64.exe` / `SSStorage-x86.exe`: 우클릭 메뉴 등록이 없는 포터블 단일 실행 파일

---

## CLI 사용법

```powershell
# 도움말 보기
SSStorage.exe --help

# 1. 비밀번호 암호화로 파일 분할 (Argon2id + AES-256-GCM)
SSStorage.exe split "D:\secret.pdf" -o "D:\out" -k 3 -n 5 --compress mszip --enc password --pass "YourStrongPass"

# 분할 키(독립 2-of-3)로 폴더 분할
SSStorage.exe split "D:\folder" -o "D:\out" -k 4 -n 7 --compress lzms --enc keyshards --kk 2 --nk 3

# 단일 샤드가 4 GB를 초과하면 확인을 요청하며, 자동화 시 -y / --yes 사용
SSStorage.exe split "D:\huge.bin" -o "D:\out" -k 2 -n 3 --compress store -y

# 2. 디렉터리 자동 검색으로 복원
SSStorage.exe restore "D:\out" -o "D:\restored" --pass "YourStrongPass"

# 키 샤드(.ssskey.*)를 이용한 원스텝 복원
SSStorage.exe restore "D:\out" -o "D:\restored" --keys "D:\keys\folder.ssskey.001" "D:\keys\folder.ssskey.002"

# 3. 샤드 무결성 검증 및 아카이브 그룹 목록 출력
SSStorage.exe verify "D:\out"

# 4. 독립 키 생성 및 키 샤드로부터 키 복원
SSStorage.exe keygen --shards-dir "D:\keys" --label backup --kk 3 --nk 5
SSStorage.exe key-restore "D:\keys" -o "D:\keys\backup.ssskey"

# 5. 우클릭 메뉴 관리 및 언어 동기화 (설치 버전 전용, --user는 관리자 권한 없는 HKCU 작업)
SSStorage.exe shell status
SSStorage.exe shell sync --lang ja-JP
SSStorage.exe shell install --user --lang en-US
SSStorage.exe shell uninstall --user
```

---

## 사용 팁

- **$K / N$ 프리셋 선택**:
  - 일상적인 다중 USB 백업: `3 / 5`(2개 손실 허용, 약 1.67배) 또는 `4 / 7`(3개 손실 허용, 약 1.75배).
  - 데이터와 키의 물리적 분리: 분할 키 파일(예: 데이터 `4 / 7` + 키 `2 / 3`)을 사용해 서로 다른 장소에 보관하세요.
  - 초대용량 파일(4 GB 이상): `10 / 16` 또는 `20 / 64`처럼 높은 $K$를 선택해 FAT32 4 GiB 제한을 피하고 복원 시 메모리 사용량을 줄이세요.
- **복원 전제 조건**: 선택한 출력 폴더가 미리 존재해야 합니다(없는 폴더를 자동 생성하지 않음). 손상된 샤드는 유효 샤드가 $K$개 이상 남아 있는 한 자동으로 건너뜁니다.
- **버전 호환성**: `0.5.1`는 바이너리 형식 `kFormatVersion = 1`을 유지하므로 `v0.1.0` / `v0.2.0` / `v0.2.1` / `v0.2.2` / `0.3.0` / `0.3.1` / `0.3.2` / `0.4.0` / `0.4.1` / `0.5.0`에서 생성한 `.sss` 및 `.ssskey` 파일과 완전히 호환됩니다.

---

## 라이선스 및 면책 조항

본 프로젝트는 **GNU General Public License v3.0(GPLv3)**으로 배포되는 자유 소프트웨어입니다. 전문은 [LICENSE](LICENSE)를 참조하세요.

- **허용**: 상업적 용도를 포함한 자유로운 사용, 복제, 수정, 재배포.
- **요구사항**: 원본 또는 수정된 파생 버전을 배포할 때 저작권 고지와 GPLv3 라이선스를 유지하고, 대응하는 전체 소스 코드를 제공하며, 파생 저작물 역시 **GPLv3**으로 공개해야 합니다.

**면책 조항**: 본 소프트웨어는 어떠한 명시적·묵시적 보증 없이 "있는 그대로(AS-IS)" 제공됩니다. 중요한 데이터에 사용하기 전에 반드시 사본으로 복원 검증을 수행하세요. 작성자는 데이터 손실, 키 분실 또는 하드웨어 장애로 인한 손해에 대해 책임지지 않습니다.
