export const AGENT_SUBSYSTEM = "s7venyoung__agent_status";
export const AGENT_STATES = { idle: 0, thinking: 1, working: 2, waiting: 3, done: 4, error: 5 };
export function encodeAgentStatus(state) {
  if (!Object.hasOwn(AGENT_STATES, state)) throw new Error("Unknown AI state");
  // Request { state: uint32, ttl_ms: uint32 }, expires if the bridge disappears.
  return new Uint8Array([8, AGENT_STATES[state], 16, 0xF0, 0x2E]); // 6000ms
}
export function agentAccepted(response) {
  const bytes = response.custom?.call?.payload;
  return bytes?.length === 2 && bytes[0] === 8 && bytes[1] === 1;
}
