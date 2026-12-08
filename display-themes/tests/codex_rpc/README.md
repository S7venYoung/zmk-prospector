# Existing quota channel host codec check

`check.c` includes the real `s7venyoung__codex_metrics` handler, generated nanopb
schema and quota cache. Compile/link like `../agent_rpc/check.c`, using that
folder's registration stubs, `../host/stubs`, `../../src`, generated headers,
and nanopb's common/decode/encode sources plus `../../src/codex_metrics.c`.
It verifies the native companion's one-wrapper payload, acknowledgement bytes,
legacy omission as unknown, invalid/malformed input, expiry and uptime wrap.
This does not exercise a real USB serial device.
