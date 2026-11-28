import { NextRequest, NextResponse } from "next/server";
import { redisConfigured, redisSet, redisLpush, redisLtrim } from "@/lib/redis";

export const runtime = "nodejs";
export const dynamic = "force-dynamic";

const HISTORY_MAX = 500; // entries kept per node

interface TelemetryBody {
  node?: number;
  seq?: number;
  depthCm?: number;
  clearanceCm?: number;
  levelPct?: number;
  riseCmMin?: number;
  tempC?: number;
  humPct?: number;
  rain?: boolean;
  alert?: number;
  uptimeMs?: number;
}

// POST /api/telemetry — called by the ESP32-S3 base station.
// Auth: Authorization: Bearer <TELEMETRY_API_KEY>
export async function POST(req: NextRequest) {
  const expected = process.env.TELEMETRY_API_KEY;
  const auth = req.headers.get("authorization") ?? "";

  if (!expected || auth !== `Bearer ${expected}`) {
    return NextResponse.json({ ok: false, error: "unauthorized" }, { status: 401 });
  }
  if (!redisConfigured()) {
    return NextResponse.json({ ok: false, error: "redis not configured" }, { status: 500 });
  }

  let body: TelemetryBody;
  try {
    body = await req.json();
  } catch {
    return NextResponse.json({ ok: false, error: "bad json" }, { status: 400 });
  }

  const node = Math.min(Math.max(Number(body.node) || 0, 0), 2);
  if (node === 0) {
    return NextResponse.json({ ok: false, error: "invalid node" }, { status: 400 });
  }

  // Sanitize + stamp server receive time (device clock may drift)
  const record = {
    node,
    seq: Number(body.seq) || 0,
    depthCm: Number(body.depthCm) || 0,
    clearanceCm: Number(body.clearanceCm) || 0,
    levelPct: Number(body.levelPct) || 0,
    riseCmMin: Number(body.riseCmMin) || 0,
    tempC: Number(body.tempC) || 0,
    humPct: Number(body.humPct) || 0,
    rain: !!body.rain,
    alert: Math.min(Math.max(Number(body.alert) || 0, 0), 3),
    uptimeMs: Number(body.uptimeMs) || 0,
    receivedAt: Date.now(),
  };

  const json = JSON.stringify(record);
  const latestKey = `latest:node${node}`;
  const histKey = `hist:node${node}`;

  try {
    await Promise.all([
      redisSet(latestKey, json),
      redisLpush(histKey, json),
      redisLtrim(histKey, 0, HISTORY_MAX - 1),
    ]);
  } catch (e) {
    return NextResponse.json(
      { ok: false, error: `store failed: ${String(e)}` },
      { status: 502 }
    );
  }

  return NextResponse.json({ ok: true, node });
}
