import { StationGuide, type StationGuideContent } from "@/components/station-guide";

export const metadata = { title: "AHT20+BMP280 기상대 설치 방법" };

const content: StationGuideContent = {
  heading: "AHT20+BMP280 기상대 설치 방법",
  summary: "온도, 습도, 기압을 이 플랫폼으로 보내는 순서입니다.",
  switchHref: "/guide/dht11",
  switchLabel: "DHT11 안내 보기",
  steps: [
    "weather_station_aht20_bmp280.ino를 ESP32에 올립니다. DHT11용 스케치는 이 센서로 보내지 못합니다.",
    "로그인 후 Data 서버 만들기에서 시트를 만들고 토큰을 복사합니다.",
    "휴대폰 WIFI를 ESP32-Setup에 연결하고 브라우저에서 192.168.4.1을 엽니다.",
    "아래 순서대로 모두 입력합니다. Sensor Name은 비어 있으니 직접 적습니다. 하나라도 비어 있으면 전송되지 않습니다.",
    "측정을 시작합니다. 기본 간격은 10분이고, 1분에서 1시간 사이로 바꿀 수 있습니다.",
    "시트 표에 온도·습도·기압이 쌓이고 공유 지도 마커가 녹색으로 반짝이면 수신된 것입니다. 마지막 수신이 1시간을 넘으면 회색입니다.",
  ],
  downloadHref: "/download/weather_station_aht20_bmp280.ino",
  downloadFile: "weather_station_aht20_bmp280.ino",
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
    "간격을 바꾸려면 메뉴에서 2. Set Interval을 고릅니다. 조이스틱을 위아래로 움직이면 1분 단위로 바뀌고(1분~60분), 버튼을 누르면 저장하고 메뉴로 돌아갑니다.",
    "메뉴에서 1. Start Measure를 고르고 버튼을 누릅니다. 바로 첫 측정을 하고, 그 뒤로 정한 간격마다 측정해 플랫폼으로 보냅니다.",
    "OLED에 온도(T), 습도(H), 기압(P, hPa)이 표시됩니다. 오른쪽 위에서 측정 간격과 WIFI 연결 상태를 확인할 수 있습니다.",
    "측정을 멈추려면 버튼을 3초간 누르고 있습니다. 화면 아래 막대가 끝까지 차면 메뉴로 돌아갑니다.",
  ],
  measureNotes: [
    "측정 화면에 있는 동안에만 측정하고 보냅니다. 메뉴로 나오면 전송도 멈춥니다.",
    "전원을 껐다 켜면 WIFI가 자동으로 연결되지 않고 간격도 10분으로 돌아갑니다. 메뉴에서 WiFi Connect를 고르면 저장된 WIFI로 바로 연결되니, 그다음 Start Measure를 다시 고릅니다. 토큰과 위치 정보는 저장되어 있어 다시 입력하지 않아도 됩니다.",
    "WIFI가 연결되지 않으면 화면에는 측정값이 나오지만 플랫폼으로는 보내지지 않습니다.",
    "Sensor Read Error!가 표시되면 센서 SDA(GPIO 4), SCL(GPIO 16), 3.3V, GND를 확인합니다. 시리얼 모니터 115200에서 센서 I2C 주소 0x38과 0x76 또는 0x77이 보여야 합니다.",
  ],
  receiveCheck: [
    "Data 서버 만들기 목록에서 시트 이름 옆에 수신 중이 표시되는지 확인합니다. 1시간 이내에 값이 들어온 시트에 표시됩니다.",
    "시트를 눌러 들어가면 위쪽에 실시간 연결됨이 보이고, 새 관측값이 들어오는 즉시 수신 기록 표 맨 위에 추가됩니다.",
    "표와 그래프 버튼으로 보기를 바꿀 수 있습니다. 그래프에서는 기온·습도·기압 변화를 한눈에 보고, 관측소가 여러 곳이면 골라서 볼 수 있습니다.",
    "CSV 받기를 누르면 전체 기록을 파일로 내려받아 엑셀이나 스프레드시트에서 분석할 수 있습니다. 기압이 없는 기록은 기압 칸이 비어 있습니다. 화면의 표에는 최신 100건만 표시됩니다.",
    "공유 지도에서 기상대 위치에 마커가 나타납니다. 지도는 약 20초마다 새로 고쳐지고, 마커를 누르면 최근 기온·습도·기압과 수신 시각이 보입니다.",
  ],
  receiveNotes: [
    "기록이 쌓이지 않으면 먼저 기상대가 측정 화면에 있는지, OLED 오른쪽 위에 WIFI 연결 표시가 있는지 확인합니다.",
    "Token, Device Name, Sensor Name, Location Name, Sender Name 중 하나라도 비어 있거나 위도·경도가 숫자가 아니면 기상대가 값을 보내지 않습니다. 3단계 참고 사항대로 설정을 다시 입력합니다.",
    "토큰을 재발급했다면 기상대에도 새 토큰을 입력해야 합니다.",
    "지도 공유를 끈 시트는 기록은 쌓이지만 공유 지도에는 나타나지 않습니다.",
    "기압이 없는 DHT11 기록은 표와 지도에서 기압이 —로 표시됩니다.",
  ],
};

export default function Aht20GuidePage() {
  return <StationGuide content={content} />;
}
