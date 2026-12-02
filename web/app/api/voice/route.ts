import { NextRequest, NextResponse } from "next/server";
import { redisConfigured, redisGet } from "@/lib/redis";

export const runtime = "nodejs";
export const dynamic = "force-dynamic";
export const maxDuration = 30;

interface NodeTelemetry {
  node: number;
  depthCm?: number;
  clearanceCm?: number;
  levelPct?: number;
  riseCmMin?: number;
  tempC?: number;
  humPct?: number;
  rain?: boolean;
  alert?: number;
  receivedAt?: number;
}

const ALERT_NAMES = ["NORMAL", "CAUTION", "WARNING", "CRITICAL"];

function formatNodeSummary(label: string, raw: string | null, nowMs: number): string {
  if (!raw) return `${label}: No data received yet (offline).`;
  try {
    const d = JSON.parse(raw) as NodeTelemetry;
    const ageSec = d.receivedAt ? Math.max(0, Math.round((nowMs - d.receivedAt) / 1000)) : -1;
    const stale = ageSec < 0 || ageSec > 60 ? ` (stale/offline, last seen ${ageSec}s ago)` : ` (online, ${ageSec}s ago)`;
    const alertStr = ALERT_NAMES[Math.min(Math.max(Number(d.alert) || 0, 0), 3)];
    return (
      `${label}${stale}: depth ${Number(d.depthCm ?? 0).toFixed(1)} cm, ` +
      `clearance ${Number(d.clearanceCm ?? 0).toFixed(0)} cm, ` +
      `rise rate ${Number(d.riseCmMin ?? 0).toFixed(1)} cm/min, ` +
      `temp ${Number(d.tempC ?? 0).toFixed(1)} C, humidity ${Number(d.humPct ?? 0).toFixed(0)}%, ` +
      `rain ${d.rain ? "YES" : "NO"}, alert ${alertStr}.`
    );
  } catch {
    return `${label}: Invalid telemetry record.`;
  }
}

/** Downsample 24 kHz 16-bit signed LE mono PCM to 16 kHz (3:2 ratio) via linear interpolation. */
function downsample24kTo16k(pcm24: Buffer): Buffer {
  const inSamples = Math.floor(pcm24.length / 2);
  if (inSamples < 2) return Buffer.alloc(0);
  const outSamples = Math.floor((inSamples * 2) / 3);
  const out = Buffer.allocUnsafe(outSamples * 2);

  for (let i = 0; i < outSamples; i++) {
    const pos = i * 1.5;
    const idx = Math.floor(pos);
    const frac = pos - idx;
    const s0 = pcm24.readInt16LE(idx * 2);
    const s1 = idx + 1 < inSamples ? pcm24.readInt16LE((idx + 1) * 2) : s0;
    const sample = Math.max(-32768, Math.min(32767, Math.round(s0 + (s1 - s0) * frac)));
    out.writeInt16LE(sample, i * 2);
  }
  return out;
}

function sanitizeHeaderAscii(text: string): string {
  return text
    .replace(/[\r\n]+/g, " ")
    .replace(/[^\x20-\x7E]/g, "")
    .trim()
    .slice(0, 240);
}

// POST /api/voice — accepts 16kHz 16-bit mono WAV (or JSON { text }) from ESP32-S3,
// injects live Redis flood telemetry, queries Gemini, and returns 16kHz 16-bit mono PCM + X-AI-Reply header.
export async function POST(req: NextRequest) {
  const expected = process.env.TELEMETRY_API_KEY;
  const auth = req.headers.get("authorization") ?? "";
  if (!expected || auth !== `Bearer ${expected}`) {
    return NextResponse.json({ ok: false, error: "unauthorized" }, { status: 401 });
  }

  const geminiKey = process.env.GEMINI_API_KEY;
  if (!geminiKey) {
    return NextResponse.json({ ok: false, error: "GEMINI_API_KEY not configured" }, { status: 500 });
  }

  const nowMs = Date.now();
  let upstreamRaw: string | null = null;
  let bridgeRaw: string | null = null;
  if (redisConfigured()) {
    try {
      [upstreamRaw, bridgeRaw] = await Promise.all([
        redisGet("latest:node1"),
        redisGet("latest:node2"),
      ]);
    } catch {
      // Proceed even if Redis lookup temporarily fails
    }
  }

  const telemetryContext = [
    formatNodeSummary("Node 1 (Upstream)", upstreamRaw, nowMs),
    formatNodeSummary("Node 2 (Bridge)", bridgeRaw, nowMs),
  ].join("\n");

  const systemPrompt =
    "You are the Barangay Sico-sico Flood Sentry AI voice assistant in Gigaquit, Surigao del Norte. " +
    "Answer the user's question clearly and concisely in 1 to 3 short sentences (under 45 words) suitable for spoken audio. " +
    "Use plain text only with no markdown, bullet points, or emojis. " +
    "If they ask about river level, flood risk, weather, or sensors, use the live telemetry below.\n\n" +
    "LIVE TELEMETRY:\n" +
    telemetryContext;

  const contentType = req.headers.get("content-type") ?? "";
  let userParts: any[];

  if (contentType.includes("application/json")) {
    const body = await req.json().catch(() => ({}));
    const text = String(body?.text ?? "").trim();
    if (!text) {
      return NextResponse.json({ ok: false, error: "empty text" }, { status: 400 });
    }
    userParts = [{ text }];
  } else {
    const ab = await req.arrayBuffer();
    if (ab.byteLength < 100) {
      return NextResponse.json({ ok: false, error: "audio too short" }, { status: 400 });
    }
    const wavB64 = Buffer.from(ab).toString("base64");
    userParts = [
      { text: "Listen to the user's spoken question and answer it." },
      { inlineData: { mimeType: "audio/wav", data: wavB64 } },
    ];
  }

  // Step 1: Understand audio + answer using live flood telemetry
  const chatRes = await fetch(
    `https://generativelanguage.googleapis.com/v1beta/models/gemini-2.5-flash:generateContent?key=${encodeURIComponent(geminiKey)}`,
    {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({
        systemInstruction: { parts: [{ text: systemPrompt }] },
        contents: [{ role: "user", parts: userParts }],
        generationConfig: { temperature: 0.4, maxOutputTokens: 160 },
      }),
    }
  );

  if (!chatRes.ok) {
    const errText = await chatRes.text().catch(() => "");
    return NextResponse.json(
      { ok: false, error: `Gemini chat failed (${chatRes.status}): ${errText.slice(0, 200)}` },
      { status: 502 }
    );
  }

  const chatJson = (await chatRes.json()) as any;
  const replyText =
    chatJson?.candidates?.[0]?.content?.parts
      ?.map((p: any) => p?.text ?? "")
      .join(" ")
      .trim() || "Sorry, I could not hear your question clearly.";

  // Step 2: Synthesize spoken reply via Gemini TTS (returns 24kHz 16-bit mono PCM)
  let pcm16: Buffer = Buffer.alloc(0);
  try {
    const ttsRes = await fetch(
      `https://generativelanguage.googleapis.com/v1beta/models/gemini-2.5-flash-preview-tts:generateContent?key=${encodeURIComponent(geminiKey)}`,
      {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({
          contents: [{ role: "user", parts: [{ text: replyText }] }],
          generationConfig: {
            responseModalities: ["AUDIO"],
            speechConfig: {
              voiceConfig: {
                prebuiltVoiceConfig: { voiceName: "Kore" },
              },
            },
          },
        }),
      }
    );

    if (ttsRes.ok) {
      const ttsJson = (await ttsRes.json()) as any;
      const b64 = ttsJson?.candidates?.[0]?.content?.parts?.[0]?.inlineData?.data;
      if (typeof b64 === "string" && b64.length > 0) {
        const pcm24 = Buffer.from(b64, "base64");
        pcm16 = downsample24kTo16k(pcm24);
        // Cap at 12 seconds (16000 * 2 * 12 = 384000 bytes) to fit comfortably in ESP32 PSRAM
        if (pcm16.length > 384000) {
          pcm16 = pcm16.subarray(0, 384000);
        }
      }
    }
  } catch {
    // Fallback: ESP32 will still display X-AI-Reply text on screen
  }

  return new NextResponse(new Uint8Array(pcm16), {
    status: 200,
    headers: {
      "Content-Type": "application/octet-stream",
      "Content-Length": String(pcm16.length),
      "X-Sample-Rate": "16000",
      "X-AI-Reply": sanitizeHeaderAscii(replyText),
      "Cache-Control": "no-store",
    },
  });
}
