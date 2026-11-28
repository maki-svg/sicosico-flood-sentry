"use client";

import { useEffect, useState, useCallback } from "react";

type Telemetry = {
  node: number;
  seq: number;
  depthCm: number;
  clearanceCm: number;
  levelPct: number;
  riseCmMin: number;
  tempC: number;
  humPct: number;
  rain: boolean;
  alert: number;
  receivedAt: number;
};

type LatestResponse = {
  ok: boolean;
  serverTime: number;
  upstream: Telemetry | null;
  bridge: Telemetry | null;
  history: Telemetry[];
};

const STAGES = ["NORMAL", "LEVEL 1: CAUTION", "LEVEL 2: SPILLWAY", "LEVEL 3: CRITICAL"];
const STAGE_COLORS = ["#22c55e", "#eab308", "#f97316", "#ef4444"];

const LINK_TIMEOUT_MS = 60000; // uploads every ~16s per node; >60s = stale

function nodeColor(d: Telemetry | null): string {
  return d ? STAGE_COLORS[d.alert] : "#8b9bb4";
}

function isOnline(d: Telemetry | null, serverTime: number): boolean {
  if (!d) return false;
  return serverTime - d.receivedAt < LINK_TIMEOUT_MS;
}

function fmtTime(ts: number): string {
  return new Date(ts).toLocaleTimeString("en-PH", { hour12: false });
}

function fmtAgo(ts: number, serverTime: number): string {
  const s = Math.max(0, Math.floor((serverTime - ts) / 1000));
  if (s < 60) return `${s}s ago`;
  return `${Math.floor(s / 60)}m ${s % 60}s ago`;
}

function NodeCard({
  title,
  data,
  serverTime,
}: {
  title: string;
  data: Telemetry | null;
  serverTime: number;
}) {
  const online = isOnline(data, serverTime);
  const color = nodeColor(data);

  return (
    <div className="card" style={{ ["--card-color" as any]: color }}>
      <div className="card-head">
        <h2>{title}</h2>
        <span className={`link ${online ? "ok" : "dead"}`}>
          {online ? "● LINK OK" : "○ OFFLINE"}
        </span>
      </div>

      {!data ? (
        <div className="empty">No data received yet</div>
      ) : (
        <>
          <div className="depth-row">
            <span className="depth">
              {data.depthCm.toFixed(1)} <small>cm</small>
            </span>
          </div>
          <div>
            <span
              className="stage"
              style={{ background: color, color: data.alert === 1 ? "#000" : "#fff" }}
            >
              {STAGES[data.alert] ?? "UNKNOWN"}
            </span>
          </div>

          <div className="bar">
            <div style={{ width: `${Math.min(100, Math.max(0, data.levelPct))}%` }} />
          </div>

          <div className="stats">
            <span className="label">Meters</span>
            <span className="value">{(data.depthCm / 100).toFixed(2)} m</span>
            <span className="label">Deck clearance</span>
            <span className="value">{data.clearanceCm.toFixed(0)} cm</span>
            <span className="label">Rate of rise</span>
            <span className={`value ${data.riseCmMin >= 5 ? "alert" : ""}`}>
              {data.riseCmMin >= 0 ? "+" : ""}
              {data.riseCmMin.toFixed(1)} cm/min
            </span>
            <span className="label">Temp / Humidity</span>
            <span className="value">
              {data.tempC.toFixed(1)}°C / {data.humPct.toFixed(0)}%
            </span>
            <span className="label">Packet #</span>
            <span className="value">{data.seq}</span>
          </div>

          <div>
            <span className={`rain-flag ${data.rain ? "yes" : "no"}`}>
              {data.rain ? "RAIN DETECTED" : "No rain"}
            </span>
          </div>

          <div className="stats" style={{ marginTop: 10 }}>
            <span className="label">Last update</span>
            <span className="value">{fmtAgo(data.receivedAt, serverTime)}</span>
          </div>
        </>
      )}
    </div>
  );
}

export default function Dashboard() {
  const [data, setData] = useState<LatestResponse | null>(null);
  const [error, setError] = useState<string | null>(null);

  const load = useCallback(async () => {
    try {
      const res = await fetch("/api/latest", { cache: "no-store" });
      const json = await res.json();
      if (json.ok) {
        setData(json);
        setError(null);
      } else {
        setError(json.error ?? "API error");
      }
    } catch (e) {
      setError(String(e));
    }
  }, []);

  useEffect(() => {
    load();
    const t = setInterval(load, 8000);
    return () => clearInterval(t);
  }, [load]);

  const worstAlert = Math.max(data?.upstream?.alert ?? 0, data?.bridge?.alert ?? 0);
  const anyOnline =
    data && (isOnline(data.upstream, data.serverTime) || isOnline(data.bridge, data.serverTime));

  const history = (data?.history ?? []).slice(-40).reverse();

  return (
    <>
      <header>
        <div>
          <h1>BDRRMC FLOOD SENTRY</h1>
          <div className="sub">
            Sico-sico River Early Warning — Barangay Sico-sico, Gigaquit, Surigao del Norte
          </div>
        </div>
        <div style={{ display: "flex", gap: 8, alignItems: "center" }}>
          {worstAlert >= 2 && (
            <span className={`badge ${worstAlert >= 3 ? "critical" : "warn"}`}>
              {STAGES[worstAlert]}
            </span>
          )}
          <span className={`badge ${anyOnline ? "online" : "offline"}`}>
            {anyOnline ? "SYSTEM ONLINE" : "NO LINK"}
          </span>
        </div>
      </header>

      <main>
        {error && (
          <div className="card" style={{ marginBottom: 18, borderColor: "#ef4444" }}>
            <div className="empty">Backend error: {error}</div>
          </div>
        )}

        <div className="grid">
          <NodeCard title="UPSTREAM NODE" data={data?.upstream ?? null} serverTime={data?.serverTime ?? Date.now()} />
          <NodeCard title="BRIDGE NODE" data={data?.bridge ?? null} serverTime={data?.serverTime ?? Date.now()} />
        </div>

        <section className="history">
          <h2>RECENT TELEMETRY</h2>
          <div className="table-wrap">
            {history.length === 0 ? (
              <div className="empty">
                No telemetry yet — the base station uploads every ~16 seconds per node.
              </div>
            ) : (
              <table>
                <thead>
                  <tr>
                    <th>Time</th>
                    <th>Node</th>
                    <th>Depth (cm)</th>
                    <th>Rise (cm/min)</th>
                    <th>Rain</th>
                    <th>Alert</th>
                    <th>Temp</th>
                  </tr>
                </thead>
                <tbody>
                  {history.map((h, i) => (
                    <tr key={i}>
                      <td>{fmtTime(h.receivedAt)}</td>
                      <td>
                        <span className={`node-tag ${h.node === 1 ? "up" : "br"}`}>
                          {h.node === 1 ? "UPSTREAM" : "BRIDGE"}
                        </span>
                      </td>
                      <td>{h.depthCm.toFixed(1)}</td>
                      <td>{h.riseCmMin >= 0 ? "+" : ""}{h.riseCmMin.toFixed(1)}</td>
                      <td>{h.rain ? "YES" : "—"}</td>
                      <td style={{ color: STAGE_COLORS[h.alert] }}>{STAGES[h.alert]}</td>
                      <td>{h.tempC.toFixed(1)}°C</td>
                    </tr>
                  ))}
                </tbody>
              </table>
            )}
          </div>
        </section>

        <div className="footer">
          BDRRMC Sentry · ESP32-S3 gateway + 2× solar LoRa nodes · data refreshes every 8s
        </div>
      </main>
    </>
  );
}
