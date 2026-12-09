// Cloudflare Pages Function for https://blueash.pages.dev/download/<file>: streams the setup program from the relay, so
// the download comes from the BlueAsh address (and does not depend on a GitHub Release existing for that version).
// ?lang=<tag> (the language picked on the site) goes into the file name; the setup reads it as BlueAsh's first language.
// ?from=<tag> (where the visitor came from: a ?from= link or the page they were sent by) goes into the name as
// "-from_<tag>" so BlueAsh can report it once, and the download is counted on the relay (day and tag only).
const TAGS = ["ko","en","zhcn","ja","ru","es","ptbr","de","fr","it","pl","tr","zhtw"];
export async function onRequest({ params, request, waitUntil }) {
  const name = String(params.name || "");
  if (!/^BlueAsh-Setup-\d+\.\d+\.\d+\.exe$/.test(name)) return new Response("Not found", { status: 404 });
  const r = await fetch("https://modepulse-relay.modepulse.workers.dev/download/" + name);
  if (!r.ok) return new Response("Not found", { status: 404 });
  const q = new URL(request.url).searchParams, tag = q.get("lang") || "", from = (q.get("from") || "").toLowerCase();
  const src = /^[a-z0-9]{1,20}$/.test(from) ? from : "";
  const file = name.replace(/\.exe$/, (src ? "-from_" + src : "") + (TAGS.includes(tag) ? "-" + tag : "") + ".exe");
  waitUntil(fetch("https://modepulse-relay.modepulse.workers.dev/usage/download?src=" + (src || "unknown")).catch(() => {}));
  const h = new Headers({ "content-type": "application/octet-stream", "content-disposition": `attachment; filename="${file}"`, "cache-control": "public, max-age=3600" });
  if (r.headers.get("content-length")) h.set("content-length", r.headers.get("content-length"));
  return new Response(r.body, { status: 200, headers: h });
}
