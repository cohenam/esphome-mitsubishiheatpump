# Vendored from ESPHome core

Verbatim copy of `esphome/components/mitsubishi_cn105` from **esphome/esphome tag `2026.6.5`**
(byte-identical to `dev` at the time of vendoring), shadowing the core component so the
`mitsubishi_cn105_ex` platform can report `hvac_action`.

## Why vendor

The compressor operating flag lives in CN105 info packet `0x06`, which the upstream driver
never requests or parses, and the driver exposes no extension point (no virtual methods,
file-static packet builders, unexpected responses stall its state machine). Upstream also
plans to mark the climate class `final` (esphome/esphome#17148). See
`../mitsubishi_cn105_ex/README.md`.

## Patch carried (the only diff vs upstream)

- `mitsubishi_cn105.h`: `Status` gains `bool operating{false};`; declare
  `parse_status_operating_`.
- `mitsubishi_cn105.cpp`: add `STATUS_MSG_OPERATING = 0x06`; extend the request chain in
  `did_transition_()` `STATUS_UPDATED` so every poll cycle ends with an operating request
  (`settings → room temp if due → operating → schedule`); dispatch `0x06` in
  `parse_status_payload_()`; new `parse_status_operating_()` reads `payload[3]`
  (payload here excludes the msg-type byte, so this is SwiCago HeatPump's `data[4]`).

## Rebasing on an ESPHome upgrade

Re-fetch the directory at the new tag, `diff -r` against this copy, and re-apply the patch
above — nothing else should differ.
