# Plane Radar

A green-on-black radar for a 3.2" ESP32 touchscreen ("Cheap Yellow Display" style, ST7789 + XPT2046 on a shared SPI bus). Shows aircraft near home with type, route, altitude and speed.

- Aircraft: [adsb.fi open data](https://github.com/adsbfi/opendata) (backup: adsb.lol)
- Routes: [adsbdb.com](https://www.adsbdb.com)
- Install in the browser: https://kskarp7.github.io/plane-radar/
- Build: `pio run`. To publish an update: bump `FW_VERSION` in `src/main.cpp`, build, copy the bins into `docs/firmware/`, bump `docs/version.json`, push. Boards check daily.
