const { contextBridge, ipcRenderer } = require("electron");

contextBridge.exposeInMainWorld("codexBridge", {
  readMetrics: () => ipcRenderer.invoke("codex:metrics"),
  readAgentStatus: () => ipcRenderer.invoke("codex:agent-status")
});
