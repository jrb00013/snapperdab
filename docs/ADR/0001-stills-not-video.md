# ADR 0001: Stills, not video
## Status
Accepted
## Context
ISO co-op sessions produce hours of mostly-redundant frames.
## Decision
Store CRC-deduped PNG stills keyed by game/session.
## Consequences
Tiny vaults, browsable contact sheets, no encoder dependency in the core.
