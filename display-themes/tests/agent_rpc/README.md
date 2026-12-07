# Host RPC codec check

`check.c` compiles the real handler and status core with nanopb and the generated
`prospector_agent.pb.c/.h`. Only Zephyr time/mutex and Studio registration/allocation
are stubbed. It checks six states, acknowledgement bytes, malformed requests,
rejected-state non-mutation and expiry across 32-bit uptime wrap.
This does not validate firmware linking, USB transport or hardware.

Compile with the host stubs (`../host/stubs`), `stubs`, the generated-header directory,
`../../src`, and nanopb include paths. Link `check.c`, `../../src/agent_status.c`,
the generated `.pb.c`, and nanopb's `pb_common.c`, `pb_decode.c`, `pb_encode.c`.
