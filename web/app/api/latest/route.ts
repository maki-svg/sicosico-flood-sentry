import { NextResponse } from "next/server";
import { redisConfigured, redisGet, redisLrange } from "@/lib/redis";

export const runtime = "nodejs";
export const dynamic = "force-dynamic";

// GET /api/latest — returns latest reading per node + recent history.
export async function GET() {
  if (!redisConfigured()) {
    return NextResponse.json({ ok: false, error: "redis not configured" }, { status: 500 });
  }

  try {
    const [n1, n2, h1, h2] = await Promise.all([
      redisGet("latest:node1"),
      redisGet("latest:node2"),
      redisLrange("hist:node1", 0, 49),
      redisLrange("hist:node2", 0, 49),
    ]);

    const parse = (s: string | null) => (s ? JSON.parse(s) : null);
    const parseList = (arr: string[]) =>
      arr.map((s) => { try { return JSON.parse(s); } catch { return null; } })
         .filter(Boolean);

    return NextResponse.json({
      ok: true,
      serverTime: Date.now(),
      upstream: parse(n1),
      bridge: parse(n2),
      history: [...parseList(h1), ...parseList(h2)]
        .sort((a: any, b: any) => a.receivedAt - b.receivedAt)
        .slice(-100),
    });
  } catch (e) {
    return NextResponse.json({ ok: false, error: String(e) }, { status: 502 });
  }
}
