# Esp-Nav

Google Maps on an ESP32 with a TFT screen, following your phone's location.

```
 ┌──────────── phone ────────────┐
 │ companion page (Web Bluetooth)│──BLE──▶  GPS position, zoom, map type
 │ Wi-Fi hotspot                 │◀─Wi-Fi─  ESP32 downloads map images
 └───────────────────────────────┘          from the Google Static Maps API
                                                     │
                                              ESP32 ──SPI──▶ 240×320 TFT
```

- **Bluetooth LE** carries the small, frequent updates: your phone's GPS position, zoom and map type.
- **Wi-Fi** carries the map images. The ESP32 joins your phone's hotspot and downloads a 240×320 JPEG of the area from Google's [Maps Static API](https://developers.google.com/maps/documentation/maps-static/overview). BLE is too slow to stream images comfortably.
- Your position is drawn as a blue dot, or an arrow while you're moving. It moves on the existing map without a new download. A new map is downloaded only when the dot drifts 50 px from the centre or you change the zoom or map type, which keeps API usage low.

You can also control it without the companion page. With your phone on the same hotspot, open **http://espnav.local** (or the IP the serial monitor shows) to search for a place, zoom, or switch map type. The same commands also work over the serial monitor.

## Hardware

| Part | Notes |
|---|---|
| ESP32 dev board (ESP32-WROOM-32, "esp32dev") | Any classic ESP32 with BLE + Wi-Fi |
| 2.4" / 2.8" SPI TFT, **ILI9341**, 240×320 | Other panels: see "Other displays" below |

### Wiring (default)

| TFT pin | ESP32 GPIO |
|---|---|
| VCC | 3V3 |
| GND | GND |
| CS | 5 |
| RESET | 4 |
| DC / RS | 2 |
| SDI / MOSI | 23 |
| SCK | 18 |
| LED / BL | 21 (or 3V3 for always-on) |
| SDO / MISO | 19 (optional) |

Pins are set in `build_flags` in `platformio.ini`. You don't need to edit TFT_eSPI's `User_Setup.h`.

## Setup

1. **Get a Google Maps API key.**
   - In the [Google Cloud Console](https://console.cloud.google.com/google/maps-apis/), create a project, enable **Maps Static API** and create an API key.
   - Billing must be enabled on the project, but Static Maps comes with a monthly free allowance that one person using this device stays well within. Check [current pricing](https://mapsplatform.google.com/pricing/).
   - Restrict the key to the Maps Static API only.
2. **Add your secrets.**
   ```sh
   cp include/secrets.example.h include/secrets.h
   ```
   Fill in your phone hotspot's SSID and password and the API key. `secrets.h` is git-ignored.
3. **Build and flash** with [PlatformIO](https://platformio.org/) (VS Code extension or CLI):
   ```sh
   pio run -t upload
   pio device monitor
   ```
4. **Turn on your phone's hotspot.** The ESP32 connects and shows a map of `DEFAULT_ADDRESS` (set in `include/config.h`).
5. **Open the companion page** on your phone and tap **Connect to Esp-Nav**, then allow Bluetooth and location access. The map switches to following you.

### Hosting the companion page

`companion/index.html` is a single file. Web Bluetooth and geolocation only work on pages served over **HTTPS**, so host it on any static HTTPS host. For example:

- **GitHub Pages:** Settings → Pages → deploy from branch, folder `/` (the page is then at `…/companion/`). On private repos this needs a paid GitHub plan.
- **Netlify Drop / Cloudflare Pages:** drag the `companion` folder in.

Browser support:
- **Android:** Chrome or Edge.
- **iPhone:** Safari has no Web Bluetooth, so use the free **Bluefy** browser.

The page keeps the screen awake, because phones stop sending GPS to web pages once the screen is off.

## Commands

The same text commands work over BLE, the web UI (`/cmd?c=…`) and Serial (115200 baud):

| Command | Effect |
|---|---|
| `40.758,-73.9855` or `40.758,-73.9855,90` | GPS fix (optional heading in degrees) |
| `zoom 17` / `zoom +` / `zoom -` | Zoom 1–21 |
| `type roadmap` / `satellite` / `terrain` / `hybrid` | Map style |
| `addr Eiffel Tower` / `addr 48.858,2.294` | Pin the map to a place |
| `follow` | Go back to following the phone |

Web UI extras: `/status` returns the current state as JSON, and `/map.jpg` returns the image currently on screen.

## Project layout

```
platformio.ini        board, libraries, TFT pins
include/config.h      defaults, refresh tuning, BLE UUIDs
include/secrets.h     your Wi-Fi + API key (create from secrets.example.h)
src/main.cpp          main loop: decides when to download vs. just move the marker
src/nav_state.*       shared state + text command parser (thread-safe)
src/map_fetcher.*     HTTPS download from Google Static Maps
src/display.*         TFT_eSPI + JPEG decode, marker, status bar
src/ble_link.*        NimBLE GATT server
src/web_ui.*          local web page at http://espnav.local
companion/index.html  phone page: GPS → BLE
```

## Other displays

Change the driver and size flags in `platformio.ini`, for example `-DST7789_DRIVER=1` for an ST7789 240×320 panel. Then update `SCREEN_W` / `SCREEN_H` in `include/config.h` to match. The map request uses `SCREEN_W×SCREEN_H`, and Static Maps allows up to 640×640.

## Limitations and notes

- **No turn-by-turn directions.** This shows a moving map. Routes could be added later with the Directions API and the Static Maps `path=` parameter.
- **TLS certificates aren't checked.** `map_fetcher.cpp` calls `client.setInsecure()` to keep the code simple. Before you rely on it, pin Google's root CA with `client.setCACert(...)`.
- **Google's terms.** The Maps Platform terms limit caching and storing map images. This firmware keeps only the image currently on screen, in RAM.
- **Memory.** A classic ESP32 with no PSRAM has enough memory for one map image (up to 90 KB) alongside Wi-Fi, BLE and TLS. If satellite maps fail with "too large", lower the zoom or use `roadmap`.
