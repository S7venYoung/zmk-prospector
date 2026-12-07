const { app, BrowserWindow, ipcMain, session } = require("electron");
const os = require("node:os");
const path = require("node:path");
const { createAgentReader } = require("./agent-status.cjs");
const readAgentStatus = createAgentReader(path.join(os.homedir(), ".codex", "sessions"));

const { Worker } = require("node:worker_threads");
let metricsPending;
function readMetrics() {
  if (!metricsPending) {
    metricsPending = new Promise((resolve, reject) => {
      const worker = new Worker(path.join(__dirname, "metrics-worker.cjs"));
      worker.once("message", resolve);
      worker.once("error", reject);
      worker.once("exit", code => { if (code) reject(new Error(`Metrics worker exited (${code})`)); });
    }).finally(() => { metricsPending = undefined; });
  }
  return metricsPending;
}

function createWindow() {
  const win = new BrowserWindow({
    width: 460,
    height: 800,
    minWidth: 420,
    minHeight: 640,
    title: "Prospector Codex",
    webPreferences: { preload: path.join(__dirname, "preload.cjs"), contextIsolation: true }
  });
  win.loadFile(path.join(__dirname, "..", "dist", "index.html"));
}

app.whenReady().then(() => {
  session.defaultSession.setPermissionCheckHandler((_wc, permission) => permission === "serial");
  session.defaultSession.setDevicePermissionHandler((details) => details.deviceType === "serial");
  session.defaultSession.on("select-serial-port", (event, ports, _wc, callback) => {
    event.preventDefault();
    const usb = ports.find((p) => /usbmodem11304/i.test(`${p.displayName} ${p.portName}`))
      || ports.find((p) => /usbmodem|usbserial|usb.*serial/i.test(`${p.displayName} ${p.portName}`));
    const named = ports.find((p) => /prospector|zmk|xiao|nice.?nano/i.test(`${p.displayName} ${p.portName}`));
    const safe = ports.find((p) => !/bluetooth|debug|wlan/i.test(`${p.displayName} ${p.portName}`));
    callback((usb || named || safe)?.portId || "");
  });
  ipcMain.handle("codex:metrics", () => readMetrics());
  ipcMain.handle("codex:agent-status", () => readAgentStatus());
  createWindow();
});

app.on("window-all-closed", () => app.quit());
