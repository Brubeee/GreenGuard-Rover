import { roverRequest } from "./rover-wifi.mjs";

const start = document.getElementById("drive-start");
const stop = document.getElementById("drive-stop");
const message = document.getElementById("drive-status");
const states = ["Stopped", "Forward pass", "Checking row end", "Return pass", "Checking row start", "Row complete", "Stopped for safety"];

let cameraActive = false;
let rover = null;
let session = "";
let starting = false;
let pollTimer;
let cameraVersion = 0;
let commandVersion = 0;

function show(text) {
  if (message.textContent !== text) message.textContent = text;
}

function refresh() {
  start.disabled = !cameraActive || starting || !rover?.readyToStart || ![0, 5].includes(rover.state);
  stop.disabled = !starting && !session;
}

function post(path, token = "") {
  return roverRequest(path, { method: "POST", session: token });
}

function stopRover() {
  const needsStop = Boolean(session || starting);
  commandVersion++;
  session = "";
  starting = false;
  rover = null;
  refresh();
  if (!needsStop) return;
  show("Stopping rover…");
  post("/api/stop").then(() => show("Stop sent.")).catch((error) => show(error.message));
}

async function poll(version) {
  try {
    if (session) await post("/api/main/heartbeat", session);
    const status = await roverRequest("/api/status");
    if (version !== cameraVersion) return;
    if (!status || !Number.isInteger(status.state)) throw new Error("The rover returned invalid status.");
    rover = status;
    const minimum = (status.minimumConfidence ?? 320) / 10;
    if (!starting) {
      if (status.state === 6) show("The rover stopped for safety. Check the path and reset the rover before starting again.");
      else if (status.readyToStart) show(`Ready to drive · ${minimum}% minimum confidence.`);
      else if (status.state === 0 || status.state === 5) show(`${states[status.state]} · waiting for guidance at ${minimum}% or higher.`);
      else show(states[status.state] ?? "Rover active");
    }
  } catch (error) {
    if (version !== cameraVersion) return;
    stopRover();
    show(error.message);
  }
  refresh();
  if (cameraActive && version === cameraVersion) pollTimer = setTimeout(() => poll(version), 400);
}

window.addEventListener("greenguard-camera", ({ detail: active }) => {
  cameraActive = active;
  clearTimeout(pollTimer);
  const version = ++cameraVersion;
  if (active) {
    show("Checking rover and live path guidance…");
    poll(version);
  } else {
    stopRover();
    show("Start the camera to check whether the rover is ready.");
  }
});

start.addEventListener("click", async () => {
  if (start.disabled) return;
  const version = ++commandVersion;
  starting = true;
  refresh();
  show("Requesting a row pass…");
  try {
    const { session: token } = await post("/api/main/claim");
    if (commandVersion !== version || !cameraActive) return;
    if (typeof token !== "string" || !token) throw new Error("The rover didn’t grant a control session.");
    session = token;
    await post("/api/start", token);
    if (commandVersion !== version || !cameraActive) {
      await post("/api/stop");
      return;
    }
    rover = null;
    show("Start sent. Waiting for the rover to confirm motion.");
  } catch (error) {
    if (commandVersion === version) {
      // The request may have arrived even if the app lost the reply.
      stopRover();
      show(error.message);
    }
  } finally {
    if (commandVersion === version) starting = false;
    refresh();
  }
});

stop.addEventListener("click", stopRover);
