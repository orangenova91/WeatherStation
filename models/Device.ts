import { Schema, model, models, type InferSchemaType, type Model } from "mongoose";

const deviceSchema = new Schema({
  sheetId: { type: Schema.Types.ObjectId, ref: "Sheet", required: true },
  deviceId: { type: String, required: true },
  // 전체 기기에서 겹치지 않는 순번. 전송 지연을 계산하는 데 쓴다.
  sequence: { type: Number, required: true },
  createdAt: { type: Date, required: true, default: Date.now },
});

deviceSchema.index({ sheetId: 1, deviceId: 1 }, { unique: true });

export type DeviceDocument = InferSchemaType<typeof deviceSchema>;

export const Device: Model<DeviceDocument> =
  (models.Device as Model<DeviceDocument>) || model<DeviceDocument>("Device", deviceSchema);

const counterSchema = new Schema({
  _id: { type: String, required: true },
  value: { type: Number, required: true, default: 0 },
});

type CounterDocument = InferSchemaType<typeof counterSchema>;

const Counter: Model<CounterDocument> =
  (models.Counter as Model<CounterDocument>) || model<CounterDocument>("Counter", counterSchema);

export async function nextSequence(name: string) {
  const counter = await Counter.findOneAndUpdate(
    { _id: name },
    { $inc: { value: 1 } },
    { upsert: true, new: true },
  );
  return counter.value - 1;
}
