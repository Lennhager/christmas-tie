// Makes the page open without internet. It is shown from the saved copy at once, and a newer
// version is fetched in the background, so an update shows the second time the page is opened.
// Raise the number when index.html and app.js change together: phones then switch to both at once.
const CACHE = 'christmas-tie-2';
const FILES = ['./', 'app.js', 'manifest.webmanifest', 'icon-192.png', 'icon-512.png'];

self.addEventListener('install', (event) => {
  event.waitUntil(caches.open(CACHE)
    .then((cache) => cache.addAll(FILES.map((file) => new Request(file, { cache: 'reload' }))))
    .then(() => self.skipWaiting()));
});

self.addEventListener('activate', (event) => event.waitUntil((async () => {
  const old = (await caches.keys()).filter((name) => name.startsWith('christmas-tie') && name !== CACHE);
  await Promise.all(old.map((name) => caches.delete(name)));
  await self.clients.claim();
})()));

self.addEventListener('fetch', (event) => {
  const { request } = event;
  if (request.method !== 'GET' || !request.url.startsWith(self.registration.scope)) return;
  event.respondWith((async () => {
    const cache = await caches.open(CACHE);
    const saved = await cache.match(request, { ignoreSearch: true });
    const fresh = fetch(request.url, { cache: 'no-cache' }).then(async (response) => {
      if (response.ok) await cache.put(request.url.split('?')[0], response.clone());
      return response;
    });
    if (!saved) return fresh;
    event.waitUntil(fresh.catch(() => {}));
    return saved;
  })());
});
