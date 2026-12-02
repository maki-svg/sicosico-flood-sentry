import { NextRequest, NextResponse } from "next/server";
import { redisConfigured, redisGet } from "@/lib/redis";

export const runtime = "nodejs";
export const dynamic = "force-dynamic";
export const maxDuration = 30;

let cachedChatModel = "";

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

/** Parse a WAV buffer, filter+resample 16-bit PCM to 16 kHz mono, trim silence & normalize. */
function wavToPcm16kMono(wav: Buffer): Buffer {
  if (wav.length < 44 || wav.toString("ascii", 0, 4) !== "RIFF") {
    return Buffer.alloc(0);
  }
  const channels = Math.max(1, wav.readUInt16LE(22));
  const srcRate = Math.max(8000, wav.readUInt32LE(24));

  // Locate "data" chunk
  let pos = 12;
  let dataStart = 44;
  let dataSize = wav.length - 44;
  while (pos + 8 <= wav.length) {
    const id = wav.toString("ascii", pos, pos + 4);
    const sz = wav.readUInt32LE(pos + 4);
    if (id === "data") {
      dataStart = pos + 8;
      dataSize = Math.min(sz, wav.length - dataStart);
      break;
    }
    pos += 8 + sz + (sz & 1);
  }

  const inFrames = Math.floor(dataSize / (2 * channels));
  if (inFrames < 2) return Buffer.alloc(0);

  // Extract mono float array and apply anti-aliasing Hamming-windowed sinc FIR when downsampling
  const mono = new Float32Array(inFrames);
  for (let i = 0; i < inFrames; i++) {
    const base = dataStart + i * 2 * channels;
    mono[i] =
      channels === 1
        ? wav.readInt16LE(base)
        : (wav.readInt16LE(base) + wav.readInt16LE(base + 2)) * 0.5;
  }

  const dstRate = 16000;
  let filtered = mono;
  if (srcRate > dstRate) {
    const halfTaps = 6; // 13-tap linear-phase low-pass FIR (~7.2 kHz cutoff)
    const fc = (0.45 * dstRate) / srcRate;
    const kernel = new Float32Array(halfTaps * 2 + 1);
    let kSum = 0;
    for (let k = -halfTaps; k <= halfTaps; k++) {
      const w = 0.54 - 0.46 * Math.cos((2 * Math.PI * (k + halfTaps)) / (2 * halfTaps));
      const h = k === 0 ? 2 * fc : Math.sin(2 * Math.PI * fc * k) / (Math.PI * k);
      const val = h * w;
      kernel[k + halfTaps] = val;
      kSum += val;
    }
    for (let k = 0; k < kernel.length; k++) kernel[k] /= kSum;

    filtered = new Float32Array(inFrames);
    for (let i = 0; i < inFrames; i++) {
      let acc = 0;
      for (let k = -halfTaps; k <= halfTaps; k++) {
        const idx = i + k < 0 ? 0 : i + k >= inFrames ? inFrames - 1 : i + k;
        acc += mono[idx] * kernel[k + halfTaps];
      }
      filtered[i] = acc;
    }
  }

  const outFrames = Math.floor((inFrames * dstRate) / srcRate);
  const resampled = new Float32Array(outFrames);
  let peak = 1;
  for (let i = 0; i < outFrames; i++) {
    const srcPos = (i * srcRate) / dstRate;
    const idx = Math.floor(srcPos);
    const frac = srcPos - idx;
    const s0 = filtered[idx];
    const s1 = idx + 1 < inFrames ? filtered[idx + 1] : s0;
    const val = s0 + (s1 - s0) * frac;
    resampled[i] = val;
    const a = Math.abs(val);
    if (a > peak) peak = a;
  }

  // Trim leading/trailing silence (keep 80ms cushion at start and 160ms at end)
  const silThresh = Math.max(80, peak * 0.015);
  let startF = 0;
  while (startF < outFrames - 1 && Math.abs(resampled[startF]) < silThresh) startF++;
  let endF = outFrames - 1;
  while (endF > startF && Math.abs(resampled[endF]) < silThresh) endF--;
  startF = Math.max(0, startF - Math.floor(dstRate * 0.08));
  endF = Math.min(outFrames - 1, endF + Math.floor(dstRate * 0.16));

  const finalFrames = Math.max(1, endF - startF + 1);
  // Compute active speech RMS and boost loudness cleanly with soft tanh limiting (no harsh clipping)
  let sumSq = 0;
  let activeCount = 0;
  for (let i = 0; i < finalFrames; i++) {
    const v = resampled[startF + i];
    if (Math.abs(v) > silThresh) {
      sumSq += v * v;
      activeCount++;
    }
  }
  const rms = activeCount > 0 ? Math.sqrt(sumSq / activeCount) : peak;
  const gain = rms > 50 ? Math.min(4.5, 9500 / rms) : 1.0;
  const out = Buffer.allocUnsafe(finalFrames * 2);
  for (let i = 0; i < finalFrames; i++) {
    const x = (resampled[startF + i] * gain) / 30000;
    const soft = Math.abs(x) <= 0.75 ? x : Math.sign(x) * (0.75 + 0.25 * Math.tanh((Math.abs(x) - 0.75) / 0.25));
    const sample = Math.max(-32767, Math.min(32767, Math.round(soft * 30000)));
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
// transcribes via Groq Whisper, answers with live Redis telemetry via Llama 3.3,
// and synthesizes 16kHz PCM speech via Groq Orpheus TTS.
export async function POST(req: NextRequest) {
  const expected = process.env.TELEMETRY_API_KEY;
  const auth = req.headers.get("authorization") ?? "";
  if (!expected || auth !== `Bearer ${expected}`) {
    return NextResponse.json({ ok: false, error: "unauthorized" }, { status: 401 });
  }

  const groqKey = process.env.GROQ_API_KEY;
  if (!groqKey) {
    return NextResponse.json({ ok: false, error: "GROQ_API_KEY not configured" }, { status: 500 });
  }

  // 1. Get user question (text JSON for testing, or WAV audio from ESP32-S3)
  let transcript = "";
  const contentType = req.headers.get("content-type") ?? "";
  if (contentType.includes("application/json")) {
    const body = await req.json().catch(() => ({}));
    transcript = String(body?.text ?? "").trim();
    if (!transcript) {
      return NextResponse.json({ ok: false, error: "empty text" }, { status: 400 });
    }
  } else {
    const ab = await req.arrayBuffer();
    if (ab.byteLength < 100) {
      return NextResponse.json({ ok: false, error: "audio too short" }, { status: 400 });
    }
    const form = new FormData();
    form.append("file", new Blob([ab], { type: "audio/wav" }), "audio.wav");
    form.append("model", "whisper-large-v3-turbo");
    form.append("response_format", "json");

    const sttRes = await fetch("https://api.groq.com/openai/v1/audio/transcriptions", {
      method: "POST",
      headers: { Authorization: `Bearer ${groqKey}` },
      body: form,
    });
    if (!sttRes.ok) {
      const errText = await sttRes.text().catch(() => "");
      return NextResponse.json(
        { ok: false, error: `Groq Whisper failed (${sttRes.status}): ${errText.slice(0, 200)}` },
        { status: 502 }
      );
    }
    const sttJson = (await sttRes.json()) as { text?: string };
    transcript = String(sttJson?.text ?? "").trim();
    if (!transcript) {
      transcript = "What is the current flood status?";
    }
  }

  // 2. Read live river telemetry from Redis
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
    "Answer clearly and concisely in 1 or 2 short sentences (under 30 words) suitable for spoken audio. " +
    "Use plain text only with no markdown, bullet points, or emojis. " +
    "If asked about river level, flood risk, weather, or sensors, use the live telemetry below.\n\n" +
    "LIVE TELEMETRY:\n" +
    telemetryContext;

  // 3. Generate reply with Groq chat (use cached working model or fast free-tier default)
  const callGroqChat = async (model: string) =>
    fetch("https://api.groq.com/openai/v1/chat/completions", {
      method: "POST",
      headers: {
        Authorization: `Bearer ${groqKey}`,
        "Content-Type": "application/json",
      },
      body: JSON.stringify({
        model,
        messages: [
          { role: "system", content: systemPrompt },
          { role: "user", content: transcript },
        ],
        temperature: 0.4,
        max_tokens: 600,
        ...(model.includes("gpt-oss") ? { reasoning_effort: "low" } : {}),
      }),
    });

  const primaryModel = cachedChatModel || "openai/gpt-oss-20b";
  let chatRes = await callGroqChat(primaryModel);
  if (chatRes.ok) {
    cachedChatModel = primaryModel;
  } else if (chatRes.status === 404 || chatRes.status === 403 || chatRes.status === 400) {
    const modelsRes = await fetch("https://api.groq.com/openai/v1/models", {
      headers: { Authorization: `Bearer ${groqKey}` },
    });
    if (modelsRes.ok) {
      const modelsJson = (await modelsRes.json()) as { data?: Array<{ id?: string; active?: boolean }> };
      const candidates = (modelsJson.data ?? [])
        .map((m) => m.id ?? "")
        .filter(
          (id) =>
            id.length > 0 &&
            !id.includes("whisper") &&
            !id.includes("orpheus") &&
            !id.includes("tts") &&
            !id.includes("guard") &&
            !id.includes("safeguard")
        );
      for (const fallbackModel of candidates.slice(0, 3)) {
        const retry = await callGroqChat(fallbackModel);
        if (retry.ok) {
          chatRes = retry;
          cachedChatModel = fallbackModel;
          break;
        }
        chatRes = retry;
      }
    }
  }

  if (!chatRes.ok) {
    const errText = await chatRes.text().catch(() => "");
    return NextResponse.json(
      { ok: false, error: `Groq chat failed (${chatRes.status}): ${errText.slice(0, 200)}` },
      { status: 502 }
    );
  }

  const chatJson = (await chatRes.json()) as any;
  const rawContent = String(chatJson?.choices?.[0]?.message?.content ?? "")
    .replace(/<think>[\s\S]*?<\/think>/gi, "")
    .trim();
  const replyText = rawContent || "Sorry, I could not process your question.";

  // 4. Synthesize spoken reply (Deepgram Aura linear16 16kHz if configured, else Groq Orpheus TTS)
  let pcm16: Buffer = Buffer.alloc(0);
  let ttsErr = "";
  const deepgramKey = process.env.DEEPGRAM_API_KEY;

  if (deepgramKey) {
    try {
      const dgRes = await fetch(
        "https://api.deepgram.com/v1/speak?model=aura-2-thalia-en&encoding=linear16&sample_rate=16000&container=none",
        {
          method: "POST",
          headers: {
            Authorization: `Token ${deepgramKey}`,
            "Content-Type": "application/json",
          },
          body: JSON.stringify({ text: replyText }),
        }
      );
      if (dgRes.ok) {
        const rawPcm = Buffer.from(await dgRes.arrayBuffer());
        // Wrap or normalize raw 16kHz PCM cleanly via same RMS + tanh limiter
        const fakeWav = Buffer.alloc(44 + rawPcm.length);
        fakeWav.write("RIFF", 0);
        fakeWav.writeUInt32LE(36 + rawPcm.length, 4);
        fakeWav.write("WAVEfmt ", 8);
        fakeWav.writeUInt32LE(16, 16);
        fakeWav.writeUInt16LE(1, 20);
        fakeWav.writeUInt16LE(1, 22);
        fakeWav.writeUInt32LE(16000, 24);
        fakeWav.writeUInt32LE(32000, 28);
        fakeWav.writeUInt16LE(2, 32);
        fakeWav.writeUInt16LE(16, 34);
        fakeWav.write("data", 36);
        fakeWav.writeUInt32LE(rawPcm.length, 40);
        rawPcm.copy(fakeWav, 44);
        pcm16 = wavToPcm16kMono(fakeWav);
        if (pcm16.length > 800000) pcm16 = pcm16.subarray(0, 800000);
      } else {
        ttsErr = `Deepgram HTTP ${dgRes.status}: ${(await dgRes.text().catch(() => "")).slice(0, 120)}`;
      }
    } catch (e) {
      ttsErr = String(e).slice(0, 120);
    }
  }

  if (pcm16.length === 0) {
    try {
      const ttsRes = await fetch("https://api.groq.com/openai/v1/audio/speech", {
        method: "POST",
        headers: {
          Authorization: `Bearer ${groqKey}`,
          "Content-Type": "application/json",
        },
        body: JSON.stringify({
          model: "canopylabs/orpheus-v1-english",
          input: replyText,
          voice: "autumn",
          response_format: "wav",
        }),
      });

      if (ttsRes.ok) {
        const wavBuf = Buffer.from(await ttsRes.arrayBuffer());
        pcm16 = wavToPcm16kMono(wavBuf);
        // Cap at 25 seconds (16000 * 2 * 25 = 800000 bytes) so sentences never clip mid-word
        if (pcm16.length > 800000) {
          pcm16 = pcm16.subarray(0, 800000);
        }
      } else if (!ttsErr) {
        ttsErr = `HTTP ${ttsRes.status}: ${(await ttsRes.text().catch(() => "")).slice(0, 120)}`;
      }
    } catch (e) {
      if (!ttsErr) ttsErr = String(e).slice(0, 120);
    }
  }

  return new NextResponse(new Uint8Array(pcm16), {
    status: 200,
    headers: {
      "Content-Type": "application/octet-stream",
      "Content-Length": String(pcm16.length),
      "X-Sample-Rate": "16000",
      "X-AI-Reply": sanitizeHeaderAscii(replyText),
      ...(ttsErr ? { "X-TTS-Error": sanitizeHeaderAscii(ttsErr) } : {}),
      "Cache-Control": "no-store",
    },
  });
}
