# ADR 0011 — High-resolution event capture (envelope + two-phase notify)

- Status: Accepted
- Date: 2026-06-14

## Context
A spike today is reported as a single scalar pair — peak level + duration (ADR
0004) — emitted only when the event *ends*. For a motorcycle pass-by this loses
the story: the duration counts only the time **above** the enter-threshold, so the
several-second ramp-up and tail (which sit below threshold but are most of what a
human hears) are invisible. "67.9 dB for 0.7 s" is technically true and practically
useless.

Two distinct shortcomings:
1. **No shape.** We keep the peak, not the envelope, so we can't see or rank the
   rise/decay of an event, nor compute integrated exposure.
2. **Late, end-of-event notification.** Classification (ADR 0008) prompts the human
   *after* the event is over, when the source is gone and the label is a guess.

The project is still in development, so we are free to break payload/DB schemas —
no backward compatibility is required.

## Decision

### Envelope capture (device)
- The firmware keeps an **always-on ring buffer** of a decimated envelope so the
  pre-roll before an event is already recorded when the spike starts.
- **Decimation: max-hold to 4 Hz** (keep the loudest 20 Hz sample in each 250 ms
  bin). Max-hold, not mean, so transient peaks — the thing that matters for
  nuisance — survive decimation.
- **Encoding: `uint8`, 0.5 dB steps** (`round((dBA − 30) × 2)`), covering 30–157 dB
  in one byte per sample. Shipped **base64 inline** in the completion payload.
- **Adaptive window:** `10 s pre-roll + (merged event span) + 10 s post-roll`,
  **capped at ~120 s** to bound the payload. Typical 15 s pass-by → ~35 s window →
  ~140 bytes → ~190 base64 chars.

### Two-phase event protocol (transport)
Each event becomes **two correlated MQTT messages** on `sound/<node>/spike`,
distinguished by a `phase` field and stitched by an **event id** the device assigns
at spike start: `eid = "<boot_nonce>-<seq>"` (boot_nonce is random per boot so
`millis()` resets across reboots can't collide).

| phase | when | carries |
|-------|------|---------|
| `start` | after a **fixed ~1 s arming delay** from spike onset | `eid`, `t_start_ms`, `baseline_db`, `trigger_db` |
| `end`   | ~10 s after the level settles (post-roll + merge done) | `eid`, `peak_db`, `duration_ms`, `env`, `env_hz`, `env_t0_ms` |

- The **onset** message drives an immediate Telegram prompt, so the phone buzzes
  while the event is still ongoing — the best shot at a correct human label.
- **Arming delay vs noise filter:** notifying at literal t=0 would buzz for sub-300 ms
  electrical blips. A **fixed ~1 s arming delay** gates the onset message instead:
  still clearly mid-event, no false buzzes, predictable.
- Schema version bumps to **v2**; PubSubClient buffer raised **512 → 1024** for the
  envelope payload.

### Merge / linger (detector)
The detector no longer finalizes the instant the level dips below the exit
threshold; it **lingers ~2.5 s** and re-absorbs any re-crossing into the same
event. This stops a single pass-by — whose level naturally oscillates near
threshold — from fragmenting into several spikes, and it is the mechanism behind
"extend an event to a minimum duration."

### Ingestion (backend)
- The `spike` table is **redefined** (no migration — dev data is disposable) to add
  `eid`, an open/complete `status`, and an `envelope` JSON column.
- Ingestion is **idempotent / upsert on `(node_id, eid)`**: onset inserts an open
  row, completion fills it in. This is *intra-protocol* robustness (not backward
  compat) — under QoS 0 either message can arrive first, or one can be dropped, so
  both handlers must work alone and in any order.
- A **stale-open sweep** closes rows whose completion never arrived after N minutes,
  flagged `incomplete`.
- Envelope-derived metrics are computed server-side: **SEL / sound exposure**, rise
  time, decay time, full-width-at-baseline. (Resolves the ADR 0004 / TASKS deferral
  of an integrated-energy metric.)

### Presentation
- Dashboard (ADR 0009) renders open rows as in-progress and draws an **envelope
  sparkline** per event once complete.
- Telegram message text is enriched on completion (peak / rise / total / SEL);
  optionally `editMessageText` to append final stats. Image sparklines deferred.

## Rationale
- Capturing the envelope, not just the peak, is the only way to represent the
  ramp/decay a human actually perceives and to rank events by total exposure.
- Notifying at onset (post-arming) maximises classification accuracy — the source
  is still present when the human is asked.
- 4 Hz / uint8 / base64 keeps fidelity adequate for a smooth acoustic envelope while
  fitting one MQTT message and trivial storage.
- Merge/linger turns noisy per-sample threshold behaviour into one clean event row.

## Consequences / to revisit
- Events between `minDurationMs` (300 ms) and the ~1 s arming gate are **recorded
  but not notified** — only a completion message fires and the backend creates the
  row silently via upsert. Acceptable: a sub-1 s event is a hard-to-classify blip.
- Completion is delayed ~10 s by the post-roll, so the row's final
  peak/duration/envelope (and any message edit) lands after the buzz.
- A long continuous loud period produces a capped (~120 s) window; the merge linger
  also keeps the baseline frozen longer (intended — ADR 0003).
- Extends ADR 0004 (detection) and ADR 0007 (transport: two-phase, v2, buffer); the
  backend changes touch ADR 0008 (ingestion) and ADR 0009 (dashboard).
- Envelope max-hold at 4 Hz is a deliberate fidelity/size trade; if richer analysis
  later needs it, raise the rate or add a separate full-rate waveform topic.
