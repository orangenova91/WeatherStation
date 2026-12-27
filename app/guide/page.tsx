import Link from "next/link";
import { PlatformFrame } from "@/components/platform-frame";

export const metadata = { title: "기상대 설치 방법" };

const choices = [
  {
    href: "/guide/dht11",
    title: "DHT11 기상대",
    body: "온도·습도를 측정합니다. 기존 배선과 weather_station.ino를 그대로 사용합니다.",
  },
  {
    href: "/guide/aht20",
    title: "AHT20+BMP280 기상대",
    body: "온도·습도·기압을 측정합니다. 센서는 OLED와 다른 I2C 핀에 연결하고, 전용 스케치를 올립니다.",
  },
  {
    href: "/guide/aht20-sync",
    title: "AHT20+BMP280 정각 측정 기상대",
    body: "매시 0, 10, 20, 30, 40, 50분에 온도·습도·기압을 측정합니다. 전원이 다시 들어오면 자동으로 측정을 이어 갑니다.",
  },
];

export default function GuidePage() {
  return (
    <PlatformFrame>
      <div className="mx-auto flex w-full max-w-3xl flex-col gap-5">
        <div>
          <h1 className="text-xl font-medium md:text-2xl">기상대 설치 방법</h1>
          <p className="mt-1 text-sm leading-6 text-muted">
            사용하는 센서에 맞는 안내를 고릅니다. 배선과 올리는 코드가 서로 다릅니다.
          </p>
        </div>
        <div className="grid gap-3 sm:grid-cols-2">
          {choices.map((choice) => (
            <Link
              key={choice.href}
              href={choice.href}
              className="rounded-2xl border border-line bg-card px-5 py-5 hover:border-muted"
            >
              <h2 className="text-base font-medium">{choice.title}</h2>
              <p className="mt-2 text-sm leading-6 text-muted">{choice.body}</p>
            </Link>
          ))}
        </div>
      </div>
    </PlatformFrame>
  );
}
