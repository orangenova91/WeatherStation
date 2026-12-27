import Link from "next/link";
import type { ReactNode } from "react";
import { CollapsibleStep } from "@/components/collapsible-step";
import { CopyItemNumber } from "@/components/copy-item-number";
import { PlatformFrame } from "@/components/platform-frame";
import { S2B_ITEM_NUMBER, S2B_URL } from "@/lib/catalog";

export type WiringSection = {
  part: string;
  pins: Array<[string, string]>;
};

export type StationGuideContent = {
  heading: string;
  summary: string;
  switchHref: string;
  switchLabel: string;
  steps: string[];
  downloadHref: string;
  downloadFile: string;
  wiring: WiringSection[];
  wiringNote: string;
  measureSetup: string[];
  measureNotes: string[];
  receiveCheck: string[];
  receiveNotes: string[];
  wifiSetup?: string[];
  wifiNotes?: string[];
};

const fields = [
  "Token. 복사한 토큰",
  "Device Name. 기기 이름",
  "Sensor Name. 센서 이름",
  "Location Name. 위치 이름",
  "Latitude. 위도",
  "Longitude. 경도",
  "Sender Name. 발신자 이름. 맨 마지막에 입력합니다",
];

const sheetSetup = [
  "계정이 없으면 왼쪽 메뉴의 가입에서 이메일과 비밀번호를 입력하고, 이메일로 받은 인증번호 6자리를 넣어 계정을 만듭니다. 계정이 있으면 로그인합니다.",
  "로그인하면 왼쪽 메뉴에 Data 서버 만들기가 나타납니다. 이 메뉴로 이동합니다.",
  "시트 만들기 칸에 시트 이름을 입력하고 만들기를 누릅니다. 예: OO초 운동장, 과학실 창가",
  "만들기를 누르면 그 시트 화면으로 바로 이동합니다. 송신 토큰 영역에서 토큰 복사를 누릅니다.",
  "복사한 토큰과 설치 장소의 위도·경도는 휴대폰 메모 등에 옮겨 둡니다. 다음 단계에서 휴대폰을 ESP32-Setup WIFI에 연결하면 인터넷이 끊기므로 미리 준비해 두는 것이 좋습니다.",
];

const sheetNotes = [
  "토큰은 ABCD-EFGH-JKMN처럼 12자리입니다. 하이픈(-)을 빼거나 소문자로 입력해도 같은 토큰으로 인식합니다.",
  "기상대마다 시트를 따로 만들면 관측 기록을 나눠 보기 쉽습니다.",
  "토큰이 다른 사람에게 알려졌다면 시트 화면에서 토큰 재발급을 누릅니다. 기존 토큰은 바로 막히므로 기상대에 새 토큰을 다시 입력해야 합니다.",
  "새 시트는 공유 지도에 표시되도록 켜져 있습니다. 지도에 보이지 않게 하려면 Data 서버 만들기 목록의 지도 공유 스위치를 끕니다.",
];

const wifiSetup = [
  "기상대 전원을 켜고 OLED에 첫 화면이 나오면 조이스틱 버튼을 눌러 메뉴를 엽니다.",
  "조이스틱을 위아래로 움직여 3. WiFi Connect를 고르고 버튼을 누릅니다. 화면에 Connect phone to: ESP32-Setup이 나타납니다.",
  "휴대폰 WIFI 설정에서 ESP32-Setup을 선택합니다. 비밀번호 없이 연결되며, 인터넷 없음 알림이 나와도 연결을 유지합니다.",
  "설정 화면이 자동으로 뜨지 않으면 휴대폰 브라우저 주소창에 192.168.4.1을 입력합니다.",
  "설정 화면에서 Configure WiFi를 누르고 기상대를 연결할 WIFI를 고른 뒤 비밀번호를 입력합니다. 같은 화면 아래 항목은 다음 단계의 순서대로 입력하고 Save를 누릅니다.",
  "연결되면 OLED에 Connected!와 WIFI 이름, IP 주소가 표시됩니다. 버튼을 누르면 메뉴로 돌아갑니다.",
];

const wifiNotes = [
  "설정 화면은 3분 동안 저장하지 않으면 닫히고 OLED에 Setup timed out이 표시됩니다. 메뉴에서 WiFi Connect를 다시 고르면 됩니다.",
  "ESP32는 2.4GHz WIFI에만 연결됩니다. 5GHz 전용 WIFI나 접속할 때 웹 로그인이 필요한 WIFI는 쓸 수 없습니다.",
  "설정하는 동안 휴대폰이 다른 WIFI로 바꾸지 않도록 모바일 데이터를 잠시 꺼 두면 좋습니다.",
  "이미 연결된 상태에서 WiFi Connect를 고르면 Already connected가 표시됩니다. 토큰이나 위치를 다시 입력하려면 이 화면에서 버튼을 3초간 눌러 WIFI 정보를 지운 뒤 WiFi Connect를 다시 고릅니다.",
];

function WiringTable({ wiring, note }: { wiring: WiringSection[]; note: string }) {
  return (
    <div className="flex flex-col gap-4">
      {wiring.map(({ part, pins }) => (
        <section key={part}>
          <h3 className="text-sm font-medium">{part}</h3>
          <table className="mt-2 w-full text-left text-xs">
            <thead className="text-muted">
              <tr>
                <th className="py-1 pr-4 font-medium">부품 핀</th>
                <th className="py-1 font-medium">ESP32</th>
              </tr>
            </thead>
            <tbody>
              {pins.map(([pin, target]) => (
                <tr key={pin} className="border-t border-line">
                  <td className="py-1.5 pr-4 font-mono">{pin}</td>
                  <td className="py-1.5 font-mono">{target}</td>
                </tr>
              ))}
            </tbody>
          </table>
        </section>
      ))}
      <p className="text-xs leading-5 text-muted">{note}</p>
    </div>
  );
}

function StepGuide({ items, notes }: { items: string[]; notes: string[] }) {
  return (
    <div className="flex flex-col gap-4">
      <ol className="flex flex-col gap-2 text-sm leading-6">
        {items.map((item, index) => (
          <li key={item} className="flex gap-2">
            <span className="shrink-0 font-mono text-xs leading-6 text-muted">{index + 1}.</span>
            <span>{item}</span>
          </li>
        ))}
      </ol>
      <ul className="flex flex-col gap-1.5 text-xs leading-5 text-muted">
        {notes.map((note) => (
          <li key={note}>· {note}</li>
        ))}
      </ul>
    </div>
  );
}

function FieldOrder() {
  return (
    <section className="rounded-2xl border border-line bg-card px-5 py-4">
      <h2 className="text-base font-medium">설정 화면 입력 순서</h2>
      <ol className="mt-3 flex flex-col gap-2 text-sm">
        {fields.map((field, index) => (
          <li key={field}>
            {index + 1}. {field}
          </li>
        ))}
      </ol>
      <p className="mt-4 text-sm leading-6 text-muted">
        시트에서 복사한 토큰을 Token 칸에 입력해야 합니다. 기기명은 사용하는 마이크로 컨트롤러(ESP32 등...), 센서명은 측정하는 센서 이름, 위치명은 측정 위치 이름입니다.
        위도·경도는 기상대를 설치할 장소의 좌표를 직접 입력합니다. PC에서는 공유 지도 위에 마우스를 올리면 왼쪽 아래에 좌표가 표시되고, 휴대폰에서는 지도 앱(구글 지도 등)에서 설치 장소를 길게 누르면 확인할 수 있습니다. ESP32-Setup에 연결하면 인터넷이 끊기므로 좌표는 미리 메모해 둡니다. 발신자명은 사용자 이름이나 닉네임을 입력합니다.
      </p>
    </section>
  );
}

export function StationGuide({ content }: { content: StationGuideContent }) {
  const stepDetails: Record<number, ReactNode> = {
    0: <WiringTable wiring={content.wiring} note={content.wiringNote} />,
    1: <StepGuide items={sheetSetup} notes={sheetNotes} />,
    2: <StepGuide items={content.wifiSetup ?? wifiSetup} notes={content.wifiNotes ?? wifiNotes} />,
    4: <StepGuide items={content.measureSetup} notes={content.measureNotes} />,
    5: <StepGuide items={content.receiveCheck} notes={content.receiveNotes} />,
  };

  return (
    <PlatformFrame>
      <div className="mx-auto flex w-full max-w-3xl flex-col gap-5">
        <div className="flex flex-col items-start justify-between gap-3 sm:flex-row sm:gap-4">
          <div>
            <p className="text-xs text-muted">
              <Link href="/guide" className="underline">
                기상대 설치 방법
              </Link>
            </p>
            <h1 className="mt-1 text-xl font-medium md:text-2xl">{content.heading}</h1>
            <p className="mt-1 text-sm text-muted">{content.summary}</p>
            <Link href={content.switchHref} className="mt-2 inline-block text-sm font-medium text-ink underline">
              {content.switchLabel}
            </Link>
          </div>
          <section className="flex shrink-0 items-center gap-2 whitespace-nowrap rounded-xl border border-line bg-card px-3 py-2 text-xs">
            <a
              href={S2B_URL}
              target="_blank"
              rel="noopener noreferrer"
              className="rounded-full bg-accent px-2 py-0.5 font-medium text-ink"
            >
              학교장터(S2B)
            </a>
            <span>
              물품번호 <span className="font-mono">{S2B_ITEM_NUMBER}</span>
            </span>
            <CopyItemNumber value={S2B_ITEM_NUMBER} compact />
          </section>
        </div>
        <div className="flex flex-col gap-3">
          <ol className="flex flex-col gap-3">
            {content.steps.slice(0, 4).map((step, index) => (
              <StepItem
                key={step}
                index={index}
                step={step}
                downloadHref={content.downloadHref}
                downloadFile={content.downloadFile}
                details={stepDetails[index]}
              />
            ))}
          </ol>
          <FieldOrder />
          <ol className="flex flex-col gap-3" start={5}>
            {content.steps.slice(4).map((step, index) => (
              <StepItem
                key={step}
                index={index + 4}
                step={step}
                downloadHref={content.downloadHref}
                downloadFile={content.downloadFile}
                details={stepDetails[index + 4]}
              />
            ))}
          </ol>
        </div>
      </div>
    </PlatformFrame>
  );
}

function StepItem({
  index,
  step,
  downloadHref,
  downloadFile,
  details,
}: {
  index: number;
  step: string;
  downloadHref: string;
  downloadFile: string;
  details?: ReactNode;
}) {
  return (
    <li className="flex gap-3 rounded-2xl border border-line bg-card px-4 py-4 md:px-5">
      <span className="mt-0.5 flex h-6 w-6 shrink-0 items-center justify-center rounded-full bg-sidebar text-xs text-white">
        {index + 1}
      </span>
      <div className="min-w-0 flex-1">
        {details ? (
          <CollapsibleStep header={<StepText index={index} step={step} downloadHref={downloadHref} downloadFile={downloadFile} />}>
            {details}
          </CollapsibleStep>
        ) : (
          <StepText index={index} step={step} downloadHref={downloadHref} downloadFile={downloadFile} />
        )}
      </div>
    </li>
  );
}

function StepText({
  index,
  step,
  downloadHref,
  downloadFile,
}: {
  index: number;
  step: string;
  downloadHref: string;
  downloadFile: string;
}) {
  return (
    <p className="text-sm leading-6">
      {index === 0 ? (
        <>
          아래(펼치기 ▾) 설계대로 기상대를 조립하고, 다음 코드(
          <a href={downloadHref} download={downloadFile} className="font-medium text-ink underline">
            {downloadFile}
          </a>
          )를 ESP32에 올립니다.
        </>
      ) : index === 1 ? (
        <>
          로그인 후{" "}
          <Link href="/sheets" className="font-medium text-ink underline">
            Data 서버 만들기
          </Link>
          에서 시트를 만들고 토큰을 복사합니다.
        </>
      ) : (
        step
      )}
    </p>
  );
}
