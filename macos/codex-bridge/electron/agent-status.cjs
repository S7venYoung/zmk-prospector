const fs = require("node:fs/promises");
const path = require("node:path");

function classify(event) {
  const payload = event.payload || {};
  if (event.type === "event_msg") {
    if (["task_started", "turn_started", "agent_reasoning"].includes(payload.type)) return "thinking";
    if (["task_complete", "turn_complete"].includes(payload.type)) return "done";
    if (payload.type === "turn_aborted") return "idle";
    if (["error", "task_failed"].includes(payload.type)) return "error";
  }
  if (event.type === "response_item") {
    if (payload.type === "reasoning") return "thinking";
    if (["function_call", "custom_tool_call", "web_search_call"].includes(payload.type)) {
      return /request_user_input/.test(payload.name || "") ? "waiting" : "working";
    }
    if (payload.type === "message" && payload.role === "assistant" && payload.phase === "final") return "done";
  }
  return null;
}

function summarize(text, now = Date.now(), previous = {}) {
  let state = previous.state || "idle";
  let changedAt = previous.changedAt || 0;
  let observedAt = previous.observedAt || 0;
  for (const line of text.split("\n")) {
    try {
      const event = JSON.parse(line);
      const timestamp = Date.parse(event.timestamp);
      if (!Number.isFinite(timestamp) || timestamp > now + 60000) continue;
      observedAt = Math.max(observedAt, timestamp);
      const next = classify(event);
      if (next !== null && timestamp >= changedAt) {
        state = next;
        changedAt = timestamp;
      }
    } catch { /* A partial JSONL line is retried when the file grows. */ }
  }
  const age = now - changedAt;
  if ((state === "done" && age > 8000) || (state === "error" && age > 15000) ||
      (state === "waiting" && age > 1800000) ||
      (["thinking", "working"].includes(state) && now - observedAt > 120000)) state = "idle";
  return { state, changedAt, observedAt };
}

function chooseSession(sessions) {
  const priority = { idle: 0, done: 1, error: 2, thinking: 3, working: 3, waiting: 4 };
  return sessions.reduce((best, item) =>
    priority[item.state] > priority[best.state] ||
    (priority[item.state] === priority[best.state] && item.changedAt > best.changedAt) ? item : best,
    { state: "idle", changedAt: 0 });
}

function createAgentReader(root) {
  let candidates = [];
  let scannedAt = 0;
  let pending;
  const cache = new Map();
  async function collect(directory, files) {
    let entries;
    try { entries = await fs.readdir(directory, { withFileTypes: true }); } catch { return; }
    for (const entry of entries) {
      const name = path.join(directory, entry.name);
      if (entry.isDirectory()) await collect(name, files);
      else if (entry.isFile() && entry.name.endsWith(".jsonl")) files.push(name);
    }
  }
  async function read() {
    const now = Date.now();
    if (!candidates.length || now - scannedAt > 5000) {
      const files = [];
      await collect(root, files);
      const stats = await Promise.all(files.map(async file => {
        try { return { file, stat: await fs.stat(file) }; } catch { return null; }
      }));
      candidates = stats.filter(Boolean).sort((a, b) => b.stat.mtimeMs - a.stat.mtimeMs).slice(0, 32).map(x => x.file);
      scannedAt = now;
      for (const file of cache.keys()) if (!candidates.includes(file)) cache.delete(file);
    }
    const states = [];
    for (const file of candidates) {
      try {
        const stat = await fs.stat(file);
        let item = cache.get(file);
        if (!item || item.modified !== stat.mtimeMs || item.size !== stat.size) {
          const handle = await fs.open(file, "r");
          let text;
          try {
            const offset = Math.max(0, stat.size - 262144);
            const buffer = Buffer.alloc(Math.min(stat.size, 262144));
            const { bytesRead } = await handle.read(buffer, 0, buffer.length, offset);
            text = buffer.subarray(0, bytesRead).toString("utf8");
            if (offset) text = text.slice(text.indexOf("\n") + 1);
          } finally { await handle.close(); }
          item = { modified: stat.mtimeMs, size: stat.size, snapshot: summarize(text, now, item?.snapshot) };
          cache.set(file, item);
        }
        item.snapshot = summarize("", now, item.snapshot);
        states.push(item.snapshot);
      } catch { /* Rotated or unavailable sessions do not stop other sessions. */ }
    }
    const best = chooseSession(states);
    return { state: best.state, source: "Codex", activeSessions: states.filter(x => ["thinking", "working", "waiting"].includes(x.state)).length };
  }
  return () => {
    if (!pending) pending = read().finally(() => { pending = undefined; });
    return pending;
  };
}
module.exports = { classify, summarize, chooseSession, createAgentReader };
