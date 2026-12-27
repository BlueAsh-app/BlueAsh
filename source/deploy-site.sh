#!/bin/sh
# Download page https://blueash.pages.dev (Cloudflare Pages project "blueash"): relay/public/index.html, privacy.html,
# code-signing.html and changelog.html (with the shared site.css/site.js), with the relay's update files linked absolutely (the relay keeps its old modepulse address: installed
# apps use it), plus site/functions (Pages Functions: /download/<setup>.exe streams the relay's copy under this address).
# A Pages deploy replaces the whole site, so every page must be listed here.
# Run from the repo: sh source/deploy-site.sh (or "sh source/deploy-site.sh preview" for preview.blueash.pages.dev)
set -e
R=https://modepulse-relay.modepulse.workers.dev
S=$(mktemp -d "${TMPDIR:-${TEMP:-/tmp}}/blueash-site-XXXXXXXX")
mkdir -p "$S/brand" && cp relay/public/brand/icon-192.png relay/public/brand/icon-512.png "$S/brand/"
sed -e "s#fetch('/update/check.txt'#fetch('$R/update/check.txt'#" -e "s#'/update/BlueAsh-'#'$R/update/BlueAsh-'#" \
    -e "s#href=\"/update/check.txt\"#href=\"$R/update/check.txt\"#" -e 's#href="/privacy.html"#href="/privacy"#g' -e 's#href="/code-signing.html"#href="/code-signing"#g' -e 's#href="/changelog.html"#href="/changelog"#g' relay/public/index.html > "$S/index.html"
for p in privacy code-signing changelog; do sed -e "s#fetch(./update/history.json.#fetch('$R/update/history.json'#" -e 's#href="/privacy.html"#href="/privacy"#g' -e 's#href="/code-signing.html"#href="/code-signing"#g' -e 's#href="/changelog.html"#href="/changelog"#g' relay/public/$p.html > "$S/$p.html"; done
cp relay/public/site.css relay/public/site.js relay/public/contours.svg "$S/"
# Browsers keep site.css and site.js for 4 hours: their address carries their content, so a new page never runs with an old copy.
for a in site.css site.js; do v=$(sha256sum "relay/public/$a" | cut -c1-10); sed -i "s#\"/$a\"#\"/$a?v=$v\"#g" "$S"/*.html; done
cp relay/public/robots.txt relay/public/sitemap.xml "$S/"
cp -r relay/public/kofi "$S/kofi" # screenshots used in the Ko-fi posts (ko-fi.com/blueash)
cp -r site/functions "$S/functions"
cd "$S" && npx --yes wrangler@4 pages deploy . --project-name blueash --branch "${1:-main}"
