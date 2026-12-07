# Prospector Codex Bridge for macOS

Existing macOS desktop bridge for Codex usage and the KUROCAT display theme (DYA value 12).
It reads local Codex JSONL lifecycle events and sends only an aggregate AI state to the receiver
through its existing ZMK Studio USB serial transport. The original quota/token sync remains optional
and continues on firmware exposing `s7venyoung__codex_metrics`. KUROCAT uses the independent
`s7venyoung__agent_status` subsystem, so quota support is not required.

AI mapping: task start/reasoning → thinking; tool calls → working; explicit
`request_user_input` tool calls → waiting; final/task complete → done; explicit failure → error;
aborted or expired activity → idle. These are inferred local session events, not a direct model
telemetry API. Other AI clients are not automatically monitored by this Codex bridge.
Multiple recent sessions are combined, with waiting and active work taking priority over background
completion. Thinking/working expire after two minutes without events, done after eight seconds,
error after fifteen seconds, and waiting after thirty minutes.

The bridge polls every 500 ms, discovers new session files every five seconds, and refreshes active
state every two seconds. Firmware expires state after six seconds without a heartbeat and returns
to normal WPM animation. No conversation content is transmitted or persisted on the receiver.
Displayed WPM always remains actual keyboard WPM; AI typing can animate while WPM is zero.

```sh
npm install
npm run build
npm start
```

Build an unsigned Apple Silicon installer and portable archive with:

```sh
pnpm dist:mac
```

The output is written to `release/`. Because this development build is not notarized, macOS may
require Control-click → Open the first time it is launched.

Flash matching firmware containing the KUROCAT AI subsystem first (or legacy Codex metrics firmware for usage-only sync). Quit DYA Studio before
connecting because both applications use the same serial device. No API key, session text, prompt,
or response content is transmitted to the receiver.

Run the event-reader and wire-contract checks with `node --test tests/agent-status.test.cjs`.
