const pending = new Map();
let nextId = 0;

globalThis.GreenGuardReply = (id, status, body) => {
  const request = pending.get(id);
  if (!request) return;
  clearTimeout(request.timer);
  pending.delete(id);
  if (status >= 200 && status < 300) {
    try { request.resolve(body ? JSON.parse(body) : null); }
    catch { request.resolve(null); }
  } else {
    let message = body;
    try { message = JSON.parse(body)?.error || message; } catch { /* Plain-text error. */ }
    request.reject(new Error(message || `Rover returned HTTP ${status}.`));
  }
};

export function roverRequest(path, { method = "GET", body = "", session = "" } = {}) {
  const native = globalThis.GreenGuardAndroid;
  if (!native) return Promise.reject(new Error("Open this screen in the GreenGuard Android app."));
  const id = String(++nextId);
  return new Promise((resolve, reject) => {
    const timer = setTimeout(() => {
      pending.delete(id);
      reject(new Error("The rover did not respond."));
    }, 1400);
    pending.set(id, { resolve, reject, timer });
    try { native.request(id, method, path, body, session); }
    catch (error) {
      clearTimeout(timer);
      pending.delete(id);
      reject(error);
    }
  });
}
