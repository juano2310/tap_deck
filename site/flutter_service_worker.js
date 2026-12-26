// The app used to live at this address and left a service worker behind in browsers that opened it.
// Browsers look here for its next version: this one takes its place and then removes itself.
// The app is now at app/, with a worker of its own.
self.addEventListener('install', () => self.skipWaiting());
self.addEventListener('activate', (event) => event.waitUntil(self.registration.unregister()));
