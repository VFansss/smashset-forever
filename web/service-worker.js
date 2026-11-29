const cachePrefix = "smashset-forever-shell-";
const cacheName = cachePrefix + "BUILD_DIGEST";
const shell = [
  "./index.html", "./audio-probe.html", "./style.css", "./app.js", "./smashset.js", "./smashset.wasm",
  "./project_info.json", "./manifest.webmanifest", "./icon-192.png", "./icon-512.png",
  "./favicon.ico", "./apple-touch-icon.png",
];

self.addEventListener("install", (event) => {
  event.waitUntil(caches.open(cacheName).then((cache) =>
    cache.addAll(shell.map((path) => new Request(path, {cache: "reload"})))
  ));
});

self.addEventListener("activate", (event) => {
  event.waitUntil(caches.keys().then((names) => Promise.all(names
    .filter((name) => name.startsWith(cachePrefix) && name !== cacheName)
    .map((name) => caches.delete(name)))));
});

self.addEventListener("fetch", (event) => {
  if (event.request.method !== "GET") return;
  const path = event.request.mode === "navigate" && event.request.url === self.registration.scope
    ? new URL("./index.html", self.registration.scope).href
    : event.request.url;
  if (!shell.some((asset) => new URL(asset, self.registration.scope).href === path)) return;
  event.respondWith(caches.open(cacheName).then((cache) =>
    cache.match(path).then((response) => response || fetch(event.request))
  ));
});
