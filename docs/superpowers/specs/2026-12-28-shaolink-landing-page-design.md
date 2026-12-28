# Shaolink landing page and admin page

Status: approved 2026-12-28

## Intent

Someone who stumbles on the node, or is pointed at it, should get a short
explanation of Shaolink: an off-grid, zero-trust communications network for
central Lisbon. It was prompted by the 2025 Iberian blackout and this year's
housing protests. Today they land on a stats menu instead.

Don will write the final copy. This work provides the structure and a first
draft that is easy to edit.

## Goals

- `/page/index.mu` is a public Shaolink page: logo, short intro, link to more.
- `/page/admin.mu` holds the current stats menu, for allowed identities only.
- The copy lives in one place, apart from the page-serving code.

## Non-goals

- Explaining Reticulum in depth. Don's larger Raspberry Pi node does that.
- Editing pages without reflashing.
- Changing who is on the allowed list, or how the list is managed.

## Approaches

1. **One short page built into the firmware (chosen).** Lightest on radio and
   memory. Changing the text means reflashing.
2. Front page plus linked pages on this node. More depth, more copy and
   airtime; the Pi node already covers it.
3. Pages stored as files on the node. Editable without reflashing, but needs
   an upload mechanism that doesn't exist.

Don chose the structure of 1 by asking for a link to the Pi node in place of
more explanation here.

## Design

### Copy: new file `ShaolinkPage.h`

- The whole page as one raw string literal in NomadNet's micron markup, so it
  can be edited as plain text without escaping.
- The logo (ANSI Shadow, 62 columns, about 1 KB) at the top.
- Draft copy as shown in the conversation. Each paragraph is a single source
  line, because micron keeps line breaks.
- A "Read more" link to the Pi node's front page:
  `da09740ae9bc2ccb95f7502cd6015500:/page/index.mu`.
- "Admin" link at the bottom.

### Pages: `Pages.h`

- `index.mu` returns the Shaolink page.
- `admin.mu` returns the existing menu and verified identity line if the
  visitor's identity is on the remote management allowed list. Otherwise it
  returns a short notice: turn on identification for this node, and if already
  identified, the identity shown isn't on the list. No menu is included.

### Access: `RNode_Firmware.ino`

| Page | Today | After |
|---|---|---|
| `index.mu` | everyone | everyone (Shaolink page) |
| `admin.mu` | n/a | everyone gets a reply; only allowed identities get the menu |
| `stack.mu`, `device.mu` | allowed list | unchanged |
| `telemetry.mu` | everyone | allowed list |

`admin.mu` checks the list itself because the library drops refused requests
without replying, which leaves the browser hanging.

## Calls made by Claude (correct as needed)

- "Identified" means on the allowed list, not merely any identity.
- Telemetry moves behind the allowed list.
- The page replaces the index on every board built from this fork.
- Target size is about 2 KB including the logo. The logo may wrap on phones.

## Verification

- `wiscore_rak4631` builds.
- On the board, over the radio: index loads without identifying; admin shows
  the notice without identifying and the menu with an allowed identity; the
  "Read more" link opens the Pi node (if it is online);
  telemetry (if a sensor is fitted) gives no reply without identifying; memory
  pools show no new allocation faults after repeated loads.
