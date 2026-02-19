# ESP8266 WifiLog

ESP8266(NodeMCU)에서 실행되는 WiFi 로그 뷰어입니다.
브라우저나 iPad에서 실시간으로 로그를 모니터링할 수 있고, OLED 디스플레이에도 최신 로그를 출력합니다.

---

## Screenshots

| Normal Mode | Retro CRT Mode |
|:-----------:|:--------------:|
| ![Normal](screenshot/screenshot2_slim.webp) | ![Retro](screenshot/screenshot1_slim.webp) |

**Hardware — ESP8266 + OLED 실동작**

![Hardware](screenshot/screenshot3_slim.webp)

---

## Features

- **실시간 로그 스트리밍** — 2초 폴링, 최대 100줄 순환 버퍼
- **4단계 로그 레벨** — `ERROR` / `WARN` / `INFO` / `DEBUG` 색상 구분
- **NTP 시간 동기화** — KST(UTC+9) 실시간 타임스탬프
- **Demo / Real 모드** — 체크박스로 데모 데이터 ↔ 실장비 데이터 전환
- **Retro CRT 모드** — 스캔라인 + 포스포 그린 + 플리커 애니메이션
- **OLED 디스플레이** — 최신 로그 1줄(3행 래핑) + IP + 로그카운트/힙 표시
- **로그 초기화** — Clear 버튼으로 버퍼 전체 삭제
- **PC 미리보기** — `index.html`로 디바이스 없이도 UI 확인 가능

---

## Hardware

| 부품 | 사양 |
|------|------|
| MCU | ESP8266 NodeMCU v2 (ESP-12E) |
| OLED | SSD1306 0.96" 128×64 I2C |
| USB-Serial | CH340 (업로드 460800 baud) |

### OLED 배선

```
ESP8266 NodeMCU    SSD1306 OLED
─────────────────────────────────
D5  (GPIO14)  →   SDA
D6  (GPIO12)  →   SCL
3V3           →   VCC
GND           →   GND
```

> **Note:** 0.96" OLED는 상단 16px(노란색) / 하단 48px(파란색)으로 나뉩니다.
> 현재 레이아웃: 타임스탬프+레벨(상단) / 구분선+메시지(중단) / IP+카운트(하단)

---

## Quick Start

### 1. 의존성 설치

[PlatformIO](https://platformio.org/) 설치 후:

```bash
git clone https://github.com/<your-id>/ESP8266_WifiLog.git
cd ESP8266_WifiLog
cp src/config.h.example src/config.h
```

### 2. WiFi 설정

`src/config.h`를 열고 실제 값으로 수정:

```cpp
#define WIFI_SSID "your-wifi-ssid"
#define WIFI_PASS "your-wifi-password"
```

### 3. 빌드 & 업로드

```bash
pio run -t upload
```

업로드 후 시리얼 모니터에서 IP 주소 확인:

```
╔══════════════════════════════╗
║  http://192.168.0.111/       ║
╚══════════════════════════════╝
```

### 4. 브라우저 접속

`http://<IP 주소>` 로 접속하면 끝.

---

## PC Preview (index.html)

디바이스 없이 UI를 미리 확인하려면:

```bash
open index.html   # macOS
start index.html  # Windows
```

- **Demo 모드**: 3초마다 로그 자동 생성
- **Connect Real**: Device IP 입력 후 실장비 연결

---

## API Endpoints

| Method | Path | Description |
|--------|------|-------------|
| GET | `/` | Web UI (HTML) |
| GET | `/logs?since=<unix_ts>` | 로그 JSON 조회 |
| POST | `/logs/clear` | 로그 버퍼 초기화 |
| GET | `/status` | 디바이스 상태 JSON |
| POST | `/demo?on=1\|0` | 데모 모드 전환 |

**응답 예시 (`/logs`)**

```json
{
  "logs": [
    { "ts": 1739934060, "level": "INFO", "msg": "WiFi connected! IP: 192.168.0.111" },
    { "ts": 1739934063, "level": "WARN", "msg": "Humidity above threshold: 82%" }
  ],
  "uptime": 185432,
  "free_heap": 33664
}
```

---

## Security Notes

| 항목 | 상태 | 설명 |
|------|------|------|
| WiFi 자격증명 | ✅ 분리됨 | `src/config.h` (gitignored) |
| HTTP 인증 | ⚠️ 없음 | 로컬 네트워크 전용 — 공용 네트워크 사용 금지 |
| CORS | ⚠️ 전체 허용 | `Access-Control-Allow-Origin: *` |
| 버퍼 오버플로 | ✅ 안전 | `strncpy` + `MAX_MSG_LEN` 경계 처리 |
| XSS | ✅ 처리됨 | 브라우저 측 `esc()` HTML 이스케이프 |

> 이 프로젝트는 **신뢰할 수 있는 로컬 네트워크 전용**입니다.
> 인터넷에 직접 노출하지 마세요.

---

## Project Structure

```
ESP8266_WifiLog/
├── src/
│   ├── main.cpp          # 펌웨어 (웹서버 + OLED + 로그 버퍼)
│   ├── config.h          # WiFi 자격증명 (gitignored)
│   └── config.h.example  # 설정 템플릿
├── screenshot/
│   ├── screenshot1_slim.webp   # Retro CRT 모드
│   ├── screenshot2_slim.webp   # Normal 모드
│   └── screenshot3_slim.webp   # 실장비 사진
├── index.html            # PC 미리보기 (디바이스 불필요)
├── platformio.ini        # PlatformIO 프로젝트 설정
└── .gitignore
```

---

## License

MIT
