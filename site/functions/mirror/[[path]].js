// Cloudflare Pages Function for https://blueash.app/mirror/<path>: the relay's static files (map data pack, OCR models,
// PUBG deep-zoom maps, update check/manifest/parts — those are cached a minute only) under the BlueAsh address. Mainland China blocks *.workers.dev (Globalping 2026-12-19: TCP
// timeouts from Beijing/Shenzhen/Guangzhou) but reaches blueash.app, so the app falls back to this when the relay fails.
// GET/HEAD only, only these folders, no "..": it cannot reach the relay's private endpoints.
const RELAY = "https://modepulse-relay.modepulse.workers.dev/";
export async function onRequest({ params, request }) {
  const path = [].concat(params.path || []).join("/");
  if ((request.method !== "GET" && request.method !== "HEAD") || !/^(data|ocr|pubg|update)\/[A-Za-z0-9._\/-]+$/.test(path) || path.includes(".."))
    return new Response("Not found", { status: 404 });
  const r = await fetch(RELAY + path, { cf: { cacheEverything: true, cacheTtl: /^(data|pubg)\//.test(path) ? 86400 : 60 } });
  if (!r.ok) return new Response("Not found", { status: r.status === 404 ? 404 : 502 });
  const h = new Headers({ "content-type": r.headers.get("content-type") || "application/octet-stream", "cache-control": "public, max-age=3600" });
  if (r.headers.get("content-length")) h.set("content-length", r.headers.get("content-length"));
  return new Response(r.body, { status: 200, headers: h });
}
