// Runs at document start on every page of the hidden player.
(() => {
  // The hidden player gets no DOM input; without this YouTube sees an idle listener and pauses each new track.
  try { Object.defineProperty(window, '_lact', { get: () => Date.now(), set: () => {}, configurable: false }); } catch {}
  // A service worker serves offline pages and push, which nobody sees here, and keeps the web process alive after the page is gone.
  const workers = navigator.serviceWorker;
  if (workers) {
    try { Object.getPrototypeOf(workers).register = () => Promise.reject(new DOMException('Not available', 'NotSupportedError')); } catch {}
    workers.getRegistrations().then((all) => all.forEach((one) => one.unregister()), () => {});
  }
  // The app publishes its own system media controls, so the page must not add a second entry.
  const session = navigator.mediaSession;
  if (!session) return;
  const proto = Object.getPrototypeOf(session);
  proto.setActionHandler = () => {};
  proto.setPositionState = () => {};
  try { Object.defineProperty(proto, 'metadata', { get: () => null, set: () => {}, configurable: false }); } catch {}
})();
