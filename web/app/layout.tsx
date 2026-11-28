import type { Metadata } from "next";
import "./globals.css";

export const metadata: Metadata = {
  title: "BDRRMC Sentry — Sico-sico Flood Dashboard",
  description: "Real-time river flood telemetry for Barangay Sico-sico, Gigaquit, Surigao del Norte",
};

export default function RootLayout({ children }: { children: React.ReactNode }) {
  return (
    <html lang="en">
      <body>{children}</body>
    </html>
  );
}
