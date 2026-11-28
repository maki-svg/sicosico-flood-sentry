// Upstash Redis REST helper — no SDK needed, plain fetch.
// Docs: https://docs.upstash.com/redis/features/restapi

const UPSTASH_URL = process.env.UPSTASH_REDIS_REST_URL ?? "";
const UPSTASH_TOKEN = process.env.UPSTASH_REDIS_REST_TOKEN ?? "";

export function redisConfigured(): boolean {
  return UPSTASH_URL.length > 0 && UPSTASH_TOKEN.length > 0;
}

// Runs a single Upstash REST command, e.g. redisCmd("set/foo/bar")
export async function redisCmd(path: string, method: "GET" | "POST" = "GET") {
  const res = await fetch(`${UPSTASH_URL}/${path}`, {
    method,
    headers: { Authorization: `Bearer ${UPSTASH_TOKEN}` },
    cache: "no-store",
  });
  if (!res.ok) throw new Error(`Upstash ${path} -> ${res.status}`);
  const text = await res.text();
  try {
    return JSON.parse(text);
  } catch {
    return text;
  }
}

export async function redisSet(key: string, value: string) {
  return redisCmd(`set/${encodeKey(key)}/${encodeValue(value)}`, "POST");
}

export async function redisGet(key: string): Promise<string | null> {
  const r = await redisCmd(`get/${encodeKey(key)}`);
  return r?.result ?? null;
}

export async function redisLpush(key: string, value: string) {
  return redisCmd(`lpush/${encodeKey(key)}/${encodeValue(value)}`, "POST");
}

export async function redisLtrim(key: string, start: number, stop: number) {
  return redisCmd(`ltrim/${encodeKey(key)}/${start}/${stop}`, "POST");
}

export async function redisLrange(key: string, start: number, stop: number): Promise<string[]> {
  const r = await redisCmd(`lrange/${encodeKey(key)}/${start}/${stop}`);
  return Array.isArray(r?.result) ? r.result : [];
}

function encodeKey(k: string) {
  return encodeURIComponent(k);
}

// Upstash REST path values must not contain unencoded slashes; encode everything.
function encodeValue(v: string) {
  return encodeURIComponent(v);
}
