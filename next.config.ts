import type { NextConfig } from "next";

const nextConfig: NextConfig = {
  /* config options here */
  outputFileTracingIncludes: {
    "/download/weather_station.ino": ["./arduino_ide/weather_station/weather_station.ino"],
    "/download/weather_station_aht20_bmp280.ino": [
      "./arduino_ide/weather_station_aht20_bmp280/weather_station_aht20_bmp280.ino",
    ],
    "/download/weather_station_aht20_bmp280_sync.ino": [
      "./arduino_ide/weather_station_aht20_bmp280_sync/weather_station_aht20_bmp280_sync.ino",
    ],
  },
  cacheComponents: true,
  partialPrefetching: true,
  turbopack: {
    rules: {
      "*.css": {
        loaders: ["@tailwindcss/turbopack"],
        as: "*.css",
      },
    },
  },
};

export default nextConfig;
