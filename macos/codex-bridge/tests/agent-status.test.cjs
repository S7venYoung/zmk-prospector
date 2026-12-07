const test = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs/promises");
const os = require("node:os");
const path = require("node:path");
const { classify, summarize, chooseSession, createAgentReader } = require("../electron/agent-status.cjs");
const now = Date.now();
function event(type, payload, time = now) { return { type, payload, timestamp: new Date(time).toISOString() }; }
function line(type, payload, time) { return JSON.stringify(event(type, payload, time)) + "\n"; }

test("Codex lifecycle and explicit user-input request mapping", () => {
  assert.equal(classify(event("event_msg", { type: "task_started" })), "thinking");
  assert.equal(classify(event("response_item", { type: "reasoning" })), "thinking");
  assert.equal(classify(event("response_item", { type: "custom_tool_call", name: "exec" })), "working");
  assert.equal(classify(event("response_item", { type: "function_call", name: "request_user_input_async" })), "waiting");
  assert.equal(classify(event("event_msg", { type: "task_complete" })), "done");
  assert.equal(classify(event("event_msg", { type: "task_failed" })), "error");
  assert.equal(classify(event("event_msg", { type: "turn_aborted" })), "idle");
  assert.equal(classify(event("event_msg", { type: "token_count" })), null);
});

test("cache preserves current state through partial lines and metadata, then expires", () => {
  const active = summarize(line("event_msg", { type: "task_started" }), now);
  assert.equal(summarize('{"incomplete":', now + 100, active).state, "thinking");
  const refreshed = summarize(line("event_msg", { type: "token_count" }, now + 100000), now + 100000, active);
  assert.equal(summarize("", now + 180000, refreshed).state, "thinking");
  assert.equal(summarize("", now + 221000, refreshed).state, "idle");
  const done = summarize(line("event_msg", { type: "task_complete" }), now);
  assert.equal(summarize("", now + 8001, done).state, "idle");
  const invalid = summarize(line("event_msg", { type: "task_started" }, now + 3600000), now);
  assert.equal(invalid.state, "idle");
});

test("active sessions take priority over completed background sessions", () => {
  assert.equal(chooseSession([{ state: "working", changedAt: 1 }, { state: "done", changedAt: 10 }]).state, "working");
  assert.equal(chooseSession([{ state: "working", changedAt: 20 }, { state: "waiting", changedAt: 10 }]).state, "waiting");
});

test("reader handles partial appends and returns only aggregate status fields", async () => {
  const root = await fs.mkdtemp(path.join(os.tmpdir(), "prospector-agent-"));
  try {
    const file = path.join(root, "session.jsonl");
    await fs.writeFile(file, line("event_msg", { type: "task_started", private_text: "DO_NOT_TRANSMIT" }));
    const read = createAgentReader(root);
    assert.deepEqual(await read(), { state: "thinking", source: "Codex", activeSessions: 1 });
    const completed = line("event_msg", { type: "task_complete" }, Date.now());
    await fs.appendFile(file, completed.slice(0, 20));
    assert.equal((await read()).state, "thinking");
    await fs.appendFile(file, completed.slice(20));
    assert.equal((await read()).state, "done");
    assert.ok(!JSON.stringify(await read()).includes("DO_NOT_TRANSMIT"));
  } finally { await fs.rm(root, { recursive: true, force: true }); }
});

test("firmware wire state, TTL and acceptance contract", async () => {
  const { encodeAgentStatus, agentAccepted } = await import("../src/agent-protocol.js");
  for (const [index, state] of ["idle", "thinking", "working", "waiting", "done", "error"].entries()) {
    assert.deepEqual([...encodeAgentStatus(state)], [8, index, 16, 240, 46]);
  }
  assert.throws(() => encodeAgentStatus("unknown"));
  assert.equal(agentAccepted({ custom: { call: { payload: new Uint8Array([8, 1]) } } }), true);
  assert.equal(agentAccepted({ custom: { call: { payload: new Uint8Array() } } }), false);
});
