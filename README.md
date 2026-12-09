# Hazard Watch — IoT Disaster Monitoring System

Hazard Watch is a working electronics engineering prototype built at Assam Engineering College. It monitors vibration and water level using two independent wireless sensor nodes. An ESP32 gateway receives their measurements, displays them on an OLED, and uploads them to Firebase. A web dashboard shows both signals on a shared timeline so viewers can see when shaking occurred and how the water level changed afterward.

**[Open the dashboard](https://disastermanagement-dashboard.vercel.app)**

Choose **Demo Mode** to explore six simulated scenarios without signing in. Choose **Live dashboard** and sign in with an authorized viewer account to see readings from the hardware.

## System architecture

| Node | Hardware | Role |
|---|---|---|
| Earthquake node | Arduino Uno, MPU6050, nRF24L01 | Measures vibration and classifies activity as normal, impact, or sustained shaking. |
| Water-level node | Arduino Nano, HC-SR04, nRF24L01 | Measures distance to the water surface, estimates its rate of rise, and reports trend, threat level, and sensor status. |
| Receiver and gateway | ESP32, nRF24L01, 128×64 SSD1306 OLED | Receives both nodes over radio, shows local readings and upload status, and sends telemetry to Firebase over Wi-Fi. |

Both sensor nodes communicate directly with the ESP32. Only the gateway needs a Wi-Fi connection. The local OLED can display incoming radio readings while the gateway is offline.

## What the dashboard shows

- **Earthquake telemetry** — Current vibration and event peak in g, estimated frequency in Hz, event duration, zero crossings, and event type.
- **Water telemetry** — Distance to the water surface in cm, rate of rise in cm/min, trend, threat level, and sensor health. The graph plots the measured sensor gap: **a downward trace means the water is rising**.
- **Combined assessment** — Compares the order and timing of sustained shaking and rapid water rise. The “Why this alert?” panel explains which observations triggered the headline.
- **Recent events and system overview** — Shows state changes, last reading times, and stale or missing data for each node.

## Example scenarios

| Observed conditions | Dashboard interpretation |
|---|---|
| Fresh readings from both nodes, stable water, and normal vibration | Normal conditions |
| Rapid water rise without a recent shaking event | Rapid water rise detected |
| Sustained shaking followed by rapid water rise within the configured time window | Potential flash-flood conditions |
| Water reaches the critical threshold, even if it rises slowly | Critical water level |
| Sustained shaking while water remains stable | Shaking detected |
| A sensor feed becomes stale | Combined assessment unavailable; the available node can still report its own warning |

The flash-flood indication is a demonstration rule based on the timing of two local measurements. It does not establish that shaking caused the water rise or provide an official flood forecast.

## Repository guide

| Folder | Contents |
|---|---|
| [`earthquake/`](./earthquake/) | Arduino Uno earthquake transmitter sketch |
| [`water_level/`](./water_level/) | Arduino Nano water-level transmitter sketch |
| [`receiver_code/`](./receiver_code/) | ESP32 receiver firmware, OLED interface, Wi-Fi and Firebase upload code |
| [`dashboard/`](./dashboard/) | Demo and live webpages, charts, Firebase viewer configuration, and assessment logic |

## Running the project

1. Upload the corresponding transmitter sketches to the Uno and Nano.
2. In `receiver_code/`, copy `settings.example.h` to `settings.h`. Enter your Wi-Fi and Firebase gateway credentials in the local copy. Keep `settings.h` out of Git.
3. Upload `receiver_code.ino` to the ESP32. Check the OLED for incoming packets from both nodes and successful Firebase uploads.
4. Configure the public Firebase Web app values in `dashboard/firebase-config.js`. Give the gateway account write access and the viewer account read access to `/telemetry`.
5. From the repository root, start a local web server:

   ```powershell
   py -m http.server 8000 --directory dashboard
