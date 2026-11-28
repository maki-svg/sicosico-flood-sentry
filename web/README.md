# Sico-sico Flood Dashboard (Web)

Real-time cloud dashboard for the BDRRMC Sentry flood early-warning system.
Next.js 15 (App Router) on Vercel + Upstash Redis (free serverless Redis).

```
ESP32-S3 base --LoRa--> 2 nodes   |   ESP32-S3 --WiFi/HTTPS--> Vercel API --> Upstash Redis --> Dashboard
```

## Architecture

| Piece | What it does |
|---|---|
| `POST /api/telemetry` | Receives JSON from the ESP32 (`Authorization: Bearer <key>`), stores latest-per-node + capped history (500 entries/node) in Redis |
| `GET /api/latest` | Returns latest reading for both nodes + merged history; consumed by the dashboard every 8 s |
| `app/page.tsx` | Auto-refreshing dashboard: two node cards (depth, stage, surge, rain, temp) + telemetry table |

## One-time setup

### 1. Create a free Upstash Redis database

1. Go to <https://console.upstash.com> → **Create Database** (pick a region near you, e.g. Singapore).
2. In the database → **REST API** tab, copy:
   - `UPSTASH_REDIS_REST_URL` (looks like `https://xxx.upstash.io`)
   - `UPSTASH_REDIS_REST_TOKEN`

### 2. Pick an API key

Generate a long random string, e.g.:

```bash
node -e "console.log(require('crypto').randomBytes(24).toString('hex'))"
```

This single key goes in **two places**: `TELEMETRY_API_KEY` in Vercel env vars AND `CLOUD_API_KEY` in the firmware.

### 3. Run locally (optional)

```bash
cd web
npm install
cp .env.example .env.local   # fill in the 3 values
npm run dev                  # http://localhost:3000
```

### 4. Deploy to Vercel

```bash
cd web
npm i -g vercel    # if needed
vercel             # first run: login, link/create project
```

Or push `web/` to a GitHub repo and import it at <https://vercel.com/new>.

Then in the Vercel project → **Settings → Environment Variables**, add:

| Variable | Value |
|---|---|
| `TELEMETRY_API_KEY` | your random key |
| `UPSTASH_REDIS_REST_URL` | from Upstash |
| `UPSTASH_REDIS_REST_TOKEN` | from Upstash |

Redeploy. Your dashboard is live at `https://<project>.vercel.app`.

### 5. Point the ESP32 at it

In `barangay_hall_base/barangay_hall_base.ino`, edit the config block:

```cpp
#define WIFI_SSID         "YourHomeWiFi"
#define WIFI_PASSWORD     "yourpassword"
#define CLOUD_API_URL     "https://your-app.vercel.app/api/telemetry"
#define CLOUD_API_KEY     "the-same-random-key-as-TELEMETRY_API_KEY"
```

Flash the base station. Within ~30 s of boot + first LoRa packets you should see telemetry on the site.

## Verifying the pipeline

```bash
# Simulate a node upload
curl -X POST https://your-app.vercel.app/api/telemetry \
  -H "Authorization: Bearer YOUR_KEY" \
  -H "Content-Type: application/json" \
  -d '{"node":1,"seq":1,"depthCm":42.5,"clearanceCm":357.5,"levelPct":10.6,"riseCmMin":0.5,"tempC":28.0,"humPct":80,"rain":false,"alert":0}'

# Check what the dashboard sees
curl https://your-app.vercel.app/api/latest
```

## Notes & limits

- **Upstash free tier:** 10k commands/day — this project uses ~3 commands per upload × ~11 uploads/hour ≈ 800/day. Comfortable.
- **Vercel free tier:** fine for this traffic. Serverless cold starts don't matter (dashboard polls every 8 s, ESP32 POSTs are async).
- **Data freshness:** server stamps `receivedAt` on receipt, so the "last update" timers stay accurate even if the device clock drifts.
- **Offline behavior:** if WiFi/internet drops, uploads silently fail — the TFT dashboard and SD card logs on the base remain the authoritative record. The web dashboard just shows stale/offline state.
- **History depth:** last 500 packets per node (~2.2 hours at 16 s cadence). Increase `HISTORY_MAX` in `api/telemetry/route.ts` if you want longer retention (watch Redis memory).
