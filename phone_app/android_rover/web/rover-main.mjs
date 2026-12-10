import { roverRequest } from "./rover-wifi.mjs";

const el = (id) => document.getElementById(id);
const status = el("rover-status");
const connect = el("rover-connect");
const disconnect = el("rover-disconnect");
const start = el("rover-start");
const stop = el("rover-stop");
const field = el("field-picker");
const stateNames = ["Stopped", "Pass 1", "Checking end gap", "Return pass", "Checking start gap", "Row complete", "Stopped for safety"];
let session = "";
let rover = null;
let heartbeat;
let busy = false;
let generation = 0;

el("rover-banner-tag").textContent = "Rover Wi-Fi";
el("rover-banner-body").textContent = "Join GreenGuard-Rover Wi-Fi to control the rover. Crop analysis and notes stay on this phone.";
el("rover-control-card").querySelector("p.muted").textContent = "Choose a field and connect to the rover. Start becomes available after the mounted phone sends usable path guidance.";
el("rover-control-card").querySelector("p.helper-text:last-child").textContent = "Crop classification and Count Plants are available in the notebook below.";

function report(message) {
  if (status.textContent !== message) status.textContent = message;
}

function refresh() {
  start.disabled = busy || !session || !field.value || !rover?.readyToStart ||
    !rover.guidanceFresh || ![0, 5].includes(rover.state);
  stop.disabled = !session;
  el("rover-field-context").textContent = field.value
    ? `Selected field: ${field.selectedOptions[0]?.textContent.trim()}` : "Choose a field before starting.";
}

function unlink(message = "Connect to the rover over GreenGuard-Rover Wi-Fi.") {
  generation++;
  clearTimeout(heartbeat);
  session = "";
  rover = null;
  busy = false;
  connect.disabled = false;
  disconnect.hidden = true;
  el("rover-link-state").textContent = "Disconnected";
  el("rover-banner-title").textContent = "Rover not connected";
  el("rover-gps-status").textContent = "Waiting for rover data.";
  report(message);
  refresh();
}

function render(data) {
  if (!data || !Number.isInteger(data.state)) throw new Error("The rover returned invalid status.");
  rover = data;
  const state = stateNames[data.state] ?? "Unknown rover state";
  const guidance = data.guidanceFresh ? `${Math.round(data.confidence / 10)}% path confidence` : "Waiting for path camera";
  report(`${state} · ${guidance}`);
  const distance = (cm) => Number.isFinite(cm) ? `${Math.round(cm)} cm` : "—";
  el("rover-gps-status").textContent = `Sonar left ${distance(data.leftCm)} · right ${distance(data.rightCm)}`;
  refresh();
}

async function poll(current) {
  try {
    const [, data] = await Promise.all([
      roverRequest("/api/main/heartbeat", { method: "POST", session }),
      roverRequest("/api/status"),
    ]);
    if (current !== generation) return;
    render(data);
    heartbeat = setTimeout(() => poll(current), 350);
  } catch (error) {
    if (current === generation) unlink(error.message);
  }
}

connect.addEventListener("click", async () => {
  const current = ++generation;
  connect.disabled = true;
  report("Connecting to the rover…");
  try {
    const reply = await roverRequest("/api/main/claim", { method: "POST" });
    if (current !== generation) return;
    if (typeof reply?.session !== "string" || !reply.session) throw new Error("The rover didn’t grant a control session.");
    session = reply.session;
    el("rover-link-state").textContent = "Connected · Wi-Fi";
    el("rover-banner-title").textContent = "Rover connected";
    disconnect.hidden = false;
    refresh();
    poll(current);
  } catch (error) {
    if (current === generation) unlink(error.message);
  }
});

start.addEventListener("click", async () => {
  if (start.disabled) return;
  const current = generation;
  busy = true;
  refresh();
  try {
    await roverRequest("/api/start", { method: "POST", session });
  } catch (error) {
    if (current === generation) report(error.message);
  } finally {
    if (current === generation) {
      busy = false;
      refresh();
    }
  }
});

function sendStop() { return roverRequest("/api/stop", { method: "POST" }); }
stop.addEventListener("click", () => sendStop().catch((error) => report(error.message)));
function dropControl() {
  if (session) sendStop().catch(() => {});
  if (session || connect.disabled) unlink();
}
disconnect.addEventListener("click", dropControl);
window.addEventListener("greenguardpause", dropControl);
window.addEventListener("pagehide", dropControl);
document.addEventListener("visibilitychange", () => { if (document.hidden) dropControl(); });
field.addEventListener("change", refresh);
new MutationObserver(refresh).observe(field, { childList: true, attributes: true, attributeFilter: ["disabled"] });
unlink();
