# Map Listing Implementation Plan

> **For agentic workers:** executed natively in-session (superpowers:executing-plans).

**Goal:** Announce the node's LoRa interface to rmap.world, editable from the admin pages.

**Architecture:** `MapAnnounce.h` is plain C++ (payload, stamp search, input parsing) so a host compiler can test it against Python RNS. `MapListing.h` holds the settings and schedule. Settings live in Provisioning; `Pages.h` adds the form.

**Tech Stack:** Arduino C++, Crypto library SHA256/HKDF, Python unittest, RNS 1.5.7, LXMF 1.2.1.

**Spec:** `docs/superpowers/specs/2026-12-29-rmap-map-listing-design.md`

## Global Constraints

- Destination `rnstransport.discovery.interface`; stamp cost 16; 20 work-block rounds.
- First announce 11 minutes after boot; every 12 hours; never under 10 minutes apart.
- Off by default; allowed list only; implementation name `microReticulum`.
- No flashing, committing or pushing without Don's say-so.

## Review Focus

- `38,7139` and ` 38.7139 ` parse; `38.7N`, `nan`, empty and out-of-range don't.
- Name containing micron characters or accents: rejected with a message, never breaks the form.
- Listed on through the Console with no location: nothing is sent.
- Saving twice within 10 minutes: one later announce with the latest values.
- Radio settings change while the stamp is being searched: search restarts.

### Task 1: `MapAnnounce.h`, `tests/test_map_announce.py`
- [ ] `std::string packInfo(const Info&)`, `class StampSearch { void start(const std::string&); bool step(uint32_t tries); const uint8_t* stamp(); }`, `bool parseNumber(const std::string&, double min, double max, double& out)`, `std::string formatNumber(double)`, `bool validName(const std::string&)`.
- [ ] Test feeds the C++ payload to `RNS.Discovery.InterfaceAnnounceHandler` and checks every field.

### Task 2: Settings and schedule (`MapListing.h`, `Provisioning.h`, `Provisioning.cpp`, `RNode_Firmware.ino`)
- [ ] `namespace MapListing { void begin(); void loop(); std::string status(); }`; the timing rule is a pure function in `MapAnnounce.h`, `bool announceDue(...)`, with host tests.

### Task 3: Admin page (`Pages.h`, `RNode_Firmware.ino`)
- [ ] `/page/map.mu`, `ALLOW_LIST`; validate everything, then save.

### Task 4: Clock limit (microReticulum fork)
- [ ] `Reticulum::readTimeOffset` limit raised to 20 years; pin the fork for `wiscore_rak4631`.

### Task 5: Build, then flash and test on the board with Don's OK.
