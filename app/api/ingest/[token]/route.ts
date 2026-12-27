import { connectDb, isDatabaseError } from "@/lib/db";
import { deviceSendDelay } from "@/lib/devices";
import { isBatchIngestBody, parseBatchIngestBody, parseIngestBody } from "@/lib/ingest";
import { jsonError, readJson } from "@/lib/http";
import { createBatchReadings, createReading } from "@/lib/readings";
import { publishReading } from "@/lib/realtime";
import { normalizeIngestToken } from "@/lib/tokens";
import { Sheet } from "@/models/Sheet";

function serverTime() {
  return Math.floor(Date.now() / 1000);
}

async function ingestBatch(ingestToken: string, body: unknown) {
  const parsed = parseBatchIngestBody(body);
  if (!parsed.ok) {
    return Response.json(
      { error: parsed.error, serverTime: serverTime() },
      { status: parsed.clockAhead ? 409 : 400 },
    );
  }

  try {
    await connectDb();
    const sheet = await Sheet.findOne({ ingestToken });
    if (!sheet) return jsonError("송신 주소를 찾을 수 없습니다.", 404);

    const sheetId = sheet._id.toString();
    const sendDelaySec = await deviceSendDelay(sheetId, parsed.value.deviceId);
    if (sendDelaySec === null) return jsonError("이 시트에 등록할 수 있는 기기 수를 넘었습니다.", 403);

    const readings = await createBatchReadings(sheetId, parsed.value);
    for (const reading of readings) publishReading(sheetId, reading);

    return Response.json(
      { ok: true, accepted: readings.length, sendDelaySec, serverTime: serverTime() },
      { status: readings.length > 0 ? 201 : 200 },
    );
  } catch (error) {
    console.error(error);
    const databaseError = isDatabaseError(error);
    return Response.json(
      { error: databaseError ? "데이터베이스에 연결할 수 없습니다." : "수신 값을 저장하지 못했습니다." },
      { status: databaseError ? 503 : 500, headers: { "Retry-After": "30" } },
    );
  }
}

export async function POST(request: Request, ctx: RouteContext<"/api/ingest/[token]">) {
  const { token } = await ctx.params;
  const ingestToken = normalizeIngestToken(token);
  if (!ingestToken) return jsonError("송신 주소를 찾을 수 없습니다.", 404);

  const body = await readJson(request);
  if (isBatchIngestBody(body)) return ingestBatch(ingestToken, body);

  const parsed = parseIngestBody(body);
  if (!parsed.ok) return jsonError(parsed.error, 400);

  try {
    await connectDb();
    const sheet = await Sheet.findOne({ ingestToken });
    if (!sheet) return jsonError("송신 주소를 찾을 수 없습니다.", 404);

    const reading = await createReading(sheet._id.toString(), parsed.value);
    publishReading(sheet._id.toString(), reading);
    return Response.json({ ok: true, id: reading.id }, { status: 201 });
  } catch (error) {
    console.error(error);
    if (isDatabaseError(error)) {
      return jsonError("데이터베이스에 연결할 수 없습니다.", 503);
    }
    return jsonError("수신 값을 저장하지 못했습니다.", 500);
  }
}
