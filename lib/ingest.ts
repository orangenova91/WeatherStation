export type IngestInput = {
  senderName: string;
  deviceName: string;
  sensorName: string;
  temperature: number;
  humidity: number;
  pressure?: number;
  locationName: string;
  latitude: number;
  longitude: number;
};

function readText(value: unknown, label: string, max: number) {
  if (typeof value !== "string" || value.trim() === "") {
    return { ok: false as const, error: `${label} 값이 필요합니다.` };
  }
  const text = value.trim();
  if (text.length > max) {
    return { ok: false as const, error: `${label}은 ${max}자 이하여야 합니다.` };
  }
  return { ok: true as const, value: text };
}

function readNumber(value: unknown) {
  if (typeof value === "number" && Number.isFinite(value)) return value;
  if (typeof value === "string" && value.trim() !== "" && Number.isFinite(Number(value))) {
    return Number(value);
  }
  return null;
}

export function parseIngestBody(
  body: unknown,
): { ok: true; value: IngestInput } | { ok: false; error: string } {
  if (!body || typeof body !== "object") {
    return { ok: false, error: "JSON 본문이 필요합니다." };
  }

  const data = body as Record<string, unknown>;
  const senderName = readText(data.senderName, "발신자명", 80);
  if (!senderName.ok) return senderName;
  const deviceName = readText(data.deviceName, "기기명", 80);
  if (!deviceName.ok) return deviceName;
  const sensorName = readText(data.sensorName, "센서명", 80);
  if (!sensorName.ok) return sensorName;
  const locationName = readText(data.locationName, "위치명", 120);
  if (!locationName.ok) return locationName;

  const temperature = readNumber(data.temperature);
  const humidity = readNumber(data.humidity);
  const latitude = readNumber(data.latitude);
  const longitude = readNumber(data.longitude);
  if (temperature === null || humidity === null || latitude === null || longitude === null) {
    return { ok: false, error: "온도, 습도, 위도, 경도는 숫자여야 합니다." };
  }
  if (latitude < -90 || latitude > 90) {
    return { ok: false, error: "위도는 -90에서 90 사이여야 합니다." };
  }
  if (longitude < -180 || longitude > 180) {
    return { ok: false, error: "경도는 -180에서 180 사이여야 합니다." };
  }

  const pressurePresent = data.pressure !== undefined && data.pressure !== null && data.pressure !== "";
  let pressure: number | undefined;
  if (pressurePresent) {
    const parsedPressure = readNumber(data.pressure);
    if (parsedPressure === null) {
      return { ok: false, error: "기압은 숫자여야 합니다." };
    }
    if (parsedPressure < 300 || parsedPressure > 1100) {
      return { ok: false, error: "기압은 300에서 1100 hPa 사이여야 합니다." };
    }
    pressure = parsedPressure;
  }

  return {
    ok: true,
    value: {
      senderName: senderName.value,
      deviceName: deviceName.value,
      sensorName: sensorName.value,
      temperature,
      humidity,
      ...(pressure !== undefined ? { pressure } : {}),
      locationName: locationName.value,
      latitude,
      longitude,
    },
  };
}

export const MEASURE_INTERVAL_SEC = 600;
export const MAX_BATCH_READINGS = 50;
/** 기기 시계가 서버보다 조금 빠른 경우를 허용한다. */
export const MAX_FUTURE_SKEW_SEC = 60;
export const MAX_READING_AGE_SEC = 48 * 60 * 60;

export type BatchReading = IngestInput & { measuredAt: Date };

export type BatchIngestInput = {
  deviceId: string;
  readings: BatchReading[];
};

export function isBatchIngestBody(body: unknown) {
  return !!body && typeof body === "object" && "readings" in body;
}

export function parseBatchIngestBody(
  body: unknown,
  now = Date.now(),
): { ok: true; value: BatchIngestInput } | { ok: false; error: string; clockAhead?: boolean } {
  if (!body || typeof body !== "object") {
    return { ok: false, error: "JSON 본문이 필요합니다." };
  }

  const data = body as Record<string, unknown>;
  const deviceId = typeof data.deviceId === "string" ? data.deviceId.trim().toLowerCase() : "";
  if (!/^[a-z0-9_-]{4,40}$/.test(deviceId)) {
    return { ok: false, error: "기기 ID가 올바르지 않습니다." };
  }
  if (!Array.isArray(data.readings)) {
    return { ok: false, error: "readings는 배열이어야 합니다." };
  }
  if (data.readings.length > MAX_BATCH_READINGS) {
    return { ok: false, error: `한 번에 ${MAX_BATCH_READINGS}건까지 보낼 수 있습니다.` };
  }

  const nowSec = Math.floor(now / 1000);
  const readings: BatchReading[] = [];
  const seen = new Set<number>();

  for (const item of data.readings as unknown[]) {
    if (!item || typeof item !== "object") {
      return { ok: false, error: "측정값 형식이 올바르지 않습니다." };
    }
    const entry = item as Record<string, unknown>;
    const measuredAt = readNumber(entry.measuredAt);
    if (measuredAt === null || !Number.isInteger(measuredAt) || measuredAt % MEASURE_INTERVAL_SEC !== 0) {
      return { ok: false, error: "측정 시각은 10분 단위 정각이어야 합니다." };
    }
    if (measuredAt > nowSec + MAX_FUTURE_SKEW_SEC) {
      return { ok: false, error: "측정 시각이 현재보다 미래입니다.", clockAhead: true };
    }

    const parsed = parseIngestBody({
      senderName: data.senderName,
      deviceName: data.deviceName,
      sensorName: data.sensorName,
      locationName: data.locationName,
      latitude: data.latitude,
      longitude: data.longitude,
      temperature: entry.temperature,
      humidity: entry.humidity,
      pressure: entry.pressure,
    });
    if (!parsed.ok) return parsed;

    // 너무 오래된 값은 버려서 나머지 기록이 막히지 않게 한다.
    if (measuredAt < nowSec - MAX_READING_AGE_SEC || seen.has(measuredAt)) continue;
    seen.add(measuredAt);
    readings.push({ ...parsed.value, measuredAt: new Date(measuredAt * 1000) });
  }

  return { ok: true, value: { deviceId, readings } };
}
