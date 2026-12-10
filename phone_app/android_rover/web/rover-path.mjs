import { CameraSession } from "./camera-session.mjs";
import { encodeGuidance, inspectRow } from "./row-guidance.mjs";
import { roverRequest } from "./rover-wifi.mjs";

const video = document.getElementById("preview");
const start = document.getElementById("start-camera");
const stop = document.getElementById("stop-camera");
const status = document.getElementById("camera-status");
const steering = document.getElementById("steering");
const confidence = document.getElementById("confidence");
const canvas = document.createElement("canvas");
const context = canvas.getContext("2d", { willReadFrequently: true });
const camera = new CameraSession({ videoElement: video });
let generation = 0;
let active = false;
let sending = false;
let scheduled = 0;
let lastFrameTime = -1;
let lastSendAt = -Infinity;
let sequence = 0;

function report(message) {
  if (status.textContent !== message) status.textContent = message;
}

function stopCamera() {
  const wasActive = active;
  generation++;
  active = false;
  cancelAnimationFrame(scheduled);
  camera.stop();
  start.disabled = false;
  stop.disabled = true;
  report("Camera stopped.");
  if (wasActive) window.dispatchEvent(new CustomEvent("greenguard-camera", { detail: false }));
}

function onFrame(now) {
  if (!active) return;
  scheduled = requestAnimationFrame(onFrame);
  if (sending || video.readyState < 2 || !video.videoWidth || now - lastSendAt < 120 || video.currentTime === lastFrameTime) return;
  lastFrameTime = video.currentTime;
  lastSendAt = now;
  const dimensions = video.videoWidth / video.videoHeight;
  canvas.width = 240;
  canvas.height = Math.min(320, Math.round(240 / dimensions));
  context.drawImage(video, 0, 0, canvas.width, canvas.height);
  const result = inspectRow(context.getImageData(0, 0, canvas.width, canvas.height));
  steering.textContent = result.steering === 0 ? "Centered" : `${result.steering < 0 ? "Left" : "Right"} ${Math.round(Math.abs(result.steering) / 10)}%`;
  confidence.textContent = `${Math.round(result.confidence / 10)}%`;
  const current = generation;
  sending = true;
  roverRequest("/api/path", { method: "POST", body: encodeGuidance(sequence++, result) })
    .then(() => { if (current === generation) report("Sending live guidance to the rover."); })
    .catch((error) => { if (current === generation) report(error.message); })
    .finally(() => { sending = false; });
}

start.addEventListener("click", async () => {
  const current = ++generation;
  start.disabled = true;
  stop.disabled = false;
  report("Opening rear camera…");
  try {
    const { stream } = await camera.start();
    if (current !== generation) return;
    stream.getVideoTracks()[0]?.addEventListener("ended", stopCamera, { once: true });
    active = true;
    window.dispatchEvent(new CustomEvent("greenguard-camera", { detail: true }));
    lastFrameTime = -1;
    scheduled = requestAnimationFrame(onFrame);
  } catch (error) {
    if (current !== generation) return;
    stopCamera();
    report(error.message);
  }
});
stop.addEventListener("click", stopCamera);
window.addEventListener("greenguardpause", () => { if (active) stopCamera(); });
window.addEventListener("pagehide", stopCamera);
document.addEventListener("visibilitychange", () => { if (document.hidden && active) stopCamera(); });
