import mongoose, { Schema, model, models, type InferSchemaType, type Model } from "mongoose";

const readingSchema = new Schema({
  sheetId: { type: Schema.Types.ObjectId, ref: "Sheet", required: true },
  senderName: { type: String, required: true },
  deviceName: { type: String, required: true },
  sensorName: { type: String, required: true },
  temperature: { type: Number, required: true },
  humidity: { type: Number, required: true },
  pressure: { type: Number },
  locationName: { type: String, required: true },
  latitude: { type: Number, required: true },
  longitude: { type: Number, required: true },
  location: {
    type: {
      type: String,
      enum: ["Point"],
      required: true,
      default: "Point",
    },
    coordinates: {
      type: [Number],
      required: true,
    },
  },
  receivedAt: { type: Date, required: true, default: Date.now },
  // 정각 측정 스케치가 보낸 기록에만 있다. 없으면 receivedAt을 측정 시각으로 본다.
  deviceId: { type: String },
  measuredAt: { type: Date },
});

readingSchema.index({ sheetId: 1, receivedAt: -1 });
readingSchema.index(
  { sheetId: 1, deviceId: 1, measuredAt: 1 },
  { unique: true, partialFilterExpression: { deviceId: { $exists: true } } },
);
readingSchema.index({ receivedAt: -1 });
readingSchema.index({ location: "2dsphere" });

export type ReadingDocument = InferSchemaType<typeof readingSchema>;

if (
  models.Reading &&
  (!models.Reading.schema.path("senderName") ||
    !models.Reading.schema.path("pressure") ||
    !models.Reading.schema.path("measuredAt"))
) {
  mongoose.deleteModel("Reading");
}

export const Reading: Model<ReadingDocument> =
  models.Reading || model<ReadingDocument>("Reading", readingSchema);
