# Changelog

All notable LZD-Isaiah changes are documented here. Product versions follow Semantic Versioning independently from the compatible upstream firmware version.

## [1.0.0] - 2026-08-10

### Added

- LZD-Isaiah product identity and independently tracked product version.
- AI Companion protocol v1 (`PHASE1A_FINAL`) with COBS framing and CRC32C.
- Companion heartbeat, CTBR commands, H7 status, and 250 Hz IMU transport.
- Control-authority gating, command validation, timeout handling, and fail-safe revocation.
- Unit coverage for protocol, safety behavior, and native flight-controller failsafe interaction.
- KAKUTEH7 prebuilt firmware, checksums, bilingual project documentation, and GitHub release material.

### Compatibility

- Based on Betaflight 4.5.2.
- Retains the `BTFL` MSP identifier for Betaflight Configurator compatibility.

