import { connectDb } from "@/lib/db";
import { isDuplicateKey } from "@/lib/http";
import { Device, nextSequence } from "@/models/Device";

const DEFAULT_SEND_WINDOW_SEC = 60;
const MAX_SEND_WINDOW_SEC = 480;
const MAX_DEVICES_PER_SHEET = 200;
const GOLDEN_RATIO = 0.6180339887498949;

export function sendWindowSec() {
  const raw = process.env.INGEST_SEND_WINDOW_SEC?.trim();
  const value = raw ? Number(raw) : DEFAULT_SEND_WINDOW_SEC;
  if (!Number.isFinite(value)) return DEFAULT_SEND_WINDOW_SEC;
  return Math.min(MAX_SEND_WINDOW_SEC, Math.max(0, Math.floor(value)));
}

/** 순번이 늘어도 지연이 구간 전체에 고르게 퍼진다. */
export function sendDelayFor(sequence: number, windowSec = sendWindowSec()) {
  const fraction = (sequence * GOLDEN_RATIO) % 1;
  return Math.floor(fraction * windowSec);
}

export async function deviceSendDelay(sheetId: string, deviceId: string) {
  await connectDb();
  const existing = await Device.findOne({ sheetId, deviceId }).lean();
  if (existing) return sendDelayFor(existing.sequence);

  if ((await Device.countDocuments({ sheetId })) >= MAX_DEVICES_PER_SHEET) return null;

  await Device.init();
  const sequence = await nextSequence("device");
  try {
    await Device.create({ sheetId, deviceId, sequence });
    return sendDelayFor(sequence);
  } catch (error) {
    if (!isDuplicateKey(error)) throw error;
    const created = await Device.findOne({ sheetId, deviceId }).lean();
    if (!created) throw error;
    return sendDelayFor(created.sequence);
  }
}
