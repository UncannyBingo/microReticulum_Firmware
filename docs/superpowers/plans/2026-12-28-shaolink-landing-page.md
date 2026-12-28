# Shaolink Landing Page Implementation Plan

> **For agentic workers:** executed natively in-session (superpowers:executing-plans).

**Goal:** Public Shaolink page at `index.mu`; stats menu moved to an identity-gated `admin.mu`.

**Architecture:** The copy is one raw string in `ShaolinkPage.h`, with no includes so a host compiler can test it. `serve_page` in `Pages.h` serves it, and gates the admin menu itself so refused visitors get a reply.

**Tech Stack:** Arduino C++ (PlatformIO), micron markup, Python unittest.

**Spec:** `docs/superpowers/specs/2026-12-28-shaolink-landing-page-design.md`

## Global Constraints

- About 2 KB including the logo; logo 62 columns.
- Read more link: `da09740ae9bc2ccb95f7502cd6015500:/page/index.mu`
- Telemetry, stack and device pages: `ALLOW_LIST` with `remote_management_allowed()`.
- No commits or flashing without Don's say-so.

## Review Focus

- Identified but not on the allowed list: notice shows their identity, no menu.
- Not identified: a reply with the notice, never a hang.
- Copy edited with a hard-wrapped paragraph or oversized text: test catches size.
- Accented Portuguese text or emoji in the copy: passes through as UTF-8.
- Empty allowed list: nobody gets the menu.

### Task 1: The page copy

**Files:** Create `ShaolinkPage.h`, `tests/test_shaolink_page.py`

**Produces:** `static const char SHAOLINK_PAGE[]`

- [ ] Test (compiles the header on the host, reads the string): size <= 3072 bytes, six logo rows of 62 columns, Read more and admin links present, no unbalanced formatting left open. Run; expect failure (no header).
- [ ] Write the header. Run `python3 -m unittest tests.test_shaolink_page`; expect pass.

### Task 2: Serving and access

**Files:** Modify `Pages.h` (`serve_page`), `RNode_Firmware.ino` (handler registration)

**Consumes:** `SHAOLINK_PAGE`

- [ ] `index.mu` returns `SHAOLINK_PAGE`; `admin.mu` returns the old menu if `remote_identity` is in `RNS::Transport::remote_management_allowed()`, otherwise the notice.
- [ ] Register `admin.mu` as `ALLOW_ALL`; change `telemetry.mu` to `ALLOW_LIST`.
- [ ] `pio run -e wiscore_rak4631`; expect SUCCESS.
- [ ] With Don's OK: flash, then check the pages over the radio per the spec.
