import { StationGuide, type StationGuideContent } from "@/components/station-guide";

export const metadata = { title: "AHT20+BMP280 정각 측정 기상대 설치 방법" };

const content: StationGuideContent = {
  heading: "AHT20+BMP280 정각 측정 기상대 설치 방법",
  summary: "10분마다 정각에 온도, 습도, 기압을 측정해 이 플랫폼으로 보내는 순서입니다.",
  switchHref: "/guide/aht20",
  switchLabel: "간격 조정형 AHT20+BMP280 안내 보기",
  steps: [
    "weather_station_aht20_bmp280_sync.ino를 ESP32에 올립니다.",
    "로그인 후 Data 서버 만들기에서 시트를 만들고 토큰을 복사합니다.",
    "휴대폰 WIFI를 ESP32-Setup에 연결하고 브라우저에서 192.168.4.1을 엽니다.",
    "아래 순서대로 모두 입력합니다. Sensor Name은 비어 있으니 직접 적습니다. 하나라도 비어 있으면 전송되지 않습니다.",
    "WIFI 설정이 끝나면 측정 화면으로 넘어갑니다. 매시 0, 10, 20, 30, 40, 50분에 측정합니다.",
    "시트 표에 온도·습도·기압이 쌓이고 공유 지도 마커가 녹색으로 반짝이면 수신된 것입니다. 마지막 수신이 1시간을 넘으면 회색입니다.",
  ],
  downloadHref: "/download/weather_station_aht20_bmp280_sync.ino",
  downloadFile: "weather_station_aht20_bmp280_sync.ino",
  wifiSetup: [
    "기상대 전원을 켜고 OLED에 첫 화면이 나오면 조이스틱 버튼을 눌러 메뉴를 엽니다.",
    "조이스틱을 위아래로 움직여 2. WiFi Connect를 고르고 버튼을 누릅니다. 화면에 Connect phone to: ESP32-Setup이 나타납니다.",
    "휴대폰 WIFI 설정에서 ESP32-Setup을 선택합니다. 비밀번호 없이 연결되며, 인터넷 없음 알림이 나와도 연결을 유지합니다.",
    "설정 화면이 자동으로 뜨지 않으면 휴대폰 브라우저 주소창에 192.168.4.1을 입력합니다.",
    "설정 화면에서 Configure WiFi를 누르고 기상대를 연결할 WIFI를 고른 뒤 비밀번호를 입력합니다. 같은 화면 아래 항목은 다음 단계의 순서대로 입력하고 Save를 누릅니다.",
    "연결되면 OLED에 Connected!와 WIFI 이름, IP 주소가 잠시 표시된 뒤 측정 화면으로 넘어갑니다.",
  ],
  wifiNotes: [
    "설정 화면은 3분 동안 저장하지 않으면 닫히고 OLED에 Setup timed out이 표시됩니다. 메뉴에서 WiFi Connect를 다시 고르면 됩니다.",
    "입력 항목이 비어 있거나 위도·경도가 숫자가 아니면 측정 화면으로 넘어가지 않습니다. 설정을 다시 입력합니다.",
    "ESP32는 2.4GHz WIFI에만 연결됩니다. 5GHz 전용 WIFI나 접속할 때 웹 로그인이 필요한 WIFI는 쓸 수 없습니다.",
    "설정하는 동안 휴대폰이 다른 WIFI로 바꾸지 않도록 모바일 데이터를 잠시 꺼 두면 좋습니다.",
    "이미 연결된 상태에서 WiFi Connect를 고르면 Already connected가 표시됩니다. 토큰이나 위치를 다시 입력하려면 이 화면에서 버튼을 3초간 눌러 WIFI 정보를 지운 뒤 WiFi Connect를 다시 고릅니다.",
  ],
  wiring: [
    {
      part: "AHT20+BMP280 (온도·습도·기압, I2C)",
      pins: [
        ["VDD", "3.3V"],
        ["GND", "GND"],
        ["SDA", "GPIO 4 (보드 표기 D4)"],
        ["SCL", "GPIO 16 (보드 표기 RX2)"],
      ],
    },
    {
      part: "OLED 디스플레이 SSD1306 128×64 (I2C, 0x3C)",
      pins: [
        ["SDA", "GPIO 21 (보드 표기 D21)"],
        ["SCL", "GPIO 22 (보드 표기 D22)"],
        ["VCC", "3.3V"],
        ["GND", "GND"],
      ],
    },
    {
      part: "조이스틱 모듈",
      pins: [
        ["VRx", "GPIO 34"],
        ["VRy", "GPIO 35 (현재 미사용)"],
        ["SW", "GPIO 32"],
        ["+5V", "3.3V"],
        ["GND", "GND"],
      ],
    },
  ],
  wiringNote:
    "센서와 OLED는 I2C 선을 나누어 연결합니다. 센서 SDA/SCL을 GPIO 21/22에 같이 꽂지 않습니다. ESP32 DEV KIT V1에서 GPIO 4는 D4, GPIO 16은 RX2입니다. RX0(GPIO 3)에 연결하지 않습니다. 조이스틱 전원도 3.3V에 연결합니다. Sensor Name에는 예를 들어 AHT20+BMP280을 직접 입력합니다.",
  measureSetup: [
    "WIFI 설정을 마치면 측정 화면이 열리고, 기상대가 인터넷에서 현재 시각을 받아 옵니다.",
    "다음 10분 정각에 첫 측정을 하고, 이후 매시 0, 10, 20, 30, 40, 50분에 측정합니다.",
    "OLED에 온도(T), 습도(H), 기압(P, hPa)이 표시됩니다. 왼쪽 위 Next는 다음 측정 시각이고, 오른쪽 위는 WIFI 연결 상태입니다.",
    "측정을 멈추려면 버튼을 3초간 누르고 있습니다. 화면 아래 막대가 끝까지 차면 메뉴로 돌아갑니다. 다시 시작하려면 1. Start Measure를 고릅니다.",
  ],
  measureNotes: [
    "측정 화면에 있는 동안에만 측정하고 보냅니다. 메뉴로 나오면 측정과 전송이 멈춥니다.",
    "전원을 껐다 켜면 저장된 WIFI에 자동으로 연결하고 측정 화면으로 들어갑니다. 토큰과 위치 정보도 저장되어 있어 다시 입력하지 않아도 됩니다.",
    "측정한 값은 기기마다 정해진 시간만큼 늦게 전송됩니다. 플랫폼에는 측정한 정각 시각으로 기록됩니다.",
    "WIFI가 끊기면 측정값을 최대 하루치(144건)까지 보관하고, 다시 연결되면 모아서 보냅니다. 화면 아래 Queued는 아직 보내지 못한 건수입니다. 전원이 꺼지면 보관 중인 값은 사라집니다.",
    "Send error가 표시되면 토큰이 맞는지 확인합니다.",
    "Sensor Read Error!가 표시되면 센서 SDA(GPIO 4), SCL(GPIO 16), 3.3V, GND를 확인합니다. 시리얼 모니터 115200에서 센서 I2C 주소 0x38과 0x76 또는 0x77이 보여야 합니다.",
  ],
  receiveCheck: [
    "Data 서버 만들기 목록에서 시트 이름 옆에 수신 중이 표시되는지 확인합니다. 1시간 이내에 값이 들어온 시트에 표시됩니다.",
    "시트를 눌러 들어가면 위쪽에 실시간 연결됨이 보이고, 새 관측값이 수신 기록 표에 측정 시각 순서로 추가됩니다.",
    "표와 그래프 버튼으로 보기를 바꿀 수 있습니다. 그래프에서는 기온·습도·기압 변화를 한눈에 보고, 관측소가 여러 곳이면 골라서 볼 수 있습니다.",
    "CSV 받기를 누르면 전체 기록을 파일로 내려받아 엑셀이나 스프레드시트에서 분석할 수 있습니다. 화면의 표에는 최신 100건만 표시됩니다.",
    "공유 지도에서 기상대 위치에 마커가 나타납니다. 지도는 약 20초마다 새로 고쳐지고, 마커를 누르면 최근 기온·습도·기압과 측정 시각이 보입니다.",
  ],
  receiveNotes: [
    "첫 기록은 다음 10분 정각이 지난 뒤에 들어옵니다.",
    "기록이 쌓이지 않으면 먼저 기상대가 측정 화면에 있는지, OLED 오른쪽 위에 WIFI 연결 표시가 있는지 확인합니다.",
    "Token, Device Name, Sensor Name, Location Name, Sender Name 중 하나라도 비어 있거나 위도·경도가 숫자가 아니면 기상대가 값을 보내지 않습니다. 3단계 참고 사항대로 설정을 다시 입력합니다.",
    "토큰을 재발급했다면 기상대에도 새 토큰을 입력해야 합니다.",
    "지도 공유를 끈 시트는 기록은 쌓이지만 공유 지도에는 나타나지 않습니다.",
  ],
};

export default function Aht20SyncGuidePage() {
  return <StationGuide content={content} />;
}
