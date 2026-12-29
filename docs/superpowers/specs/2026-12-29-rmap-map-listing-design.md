# Map listing (RMAP) design

Status: approved 2026-12-29

## Intent

Make Shaolink nodes discoverable on rmap.world, so people can find the
network. RMAP lists nodes that send Reticulum's standard discoverable-interface
announce, which this firmware can't send today. Don is happy to publish the
real location, since a transmitter can be located by its signal anyway.

## Goals

- A node can announce its LoRa interface, name and location to the map.
- An allowed identity can edit the listing from the NomadNet admin pages.
- The same settings appear in the RNode Console, over USB or remotely.

## Non-goals

- Discovering or displaying other nodes. Listing UDP or WiFi interfaces.
- Encrypted listings, publishing network passphrases, or GPS.
- The Raspberry Pi ("Yumekuukan"). Don is fixing that separately.

## Constraints

- RMAP says it only accepts connections from official Python Reticulum. This
  node connects through others, and unofficial nodes are listed today, but
  RMAP could block it. The node identifies itself honestly as microReticulum.
- RMAP drops nodes after 7 days without an announce and penalises frequent
  announces (under 10 minutes apart is never acceptable).
- An announce must fit in 500 bytes. This one is about 330.
- About 60 KB of flash is free on the RAK4631.

## Approaches

1. **Admin page on top of the settings system (chosen by Don).** Two ways in,
   one set of stored values.
2. Settings system only. Least code, but needs the Console every time.
3. Location built into the firmware. Needs a separate build for every node.

## Design

### Settings (`Provisioning.h`, `Provisioning.cpp`)

A new "Map Listing" group with a new, permanent ID. Changes apply without a
reboot.

| Setting | Default | Accepted |
|---|---|---|
| Listed | off | on/off |
| Name | the NomadNet name | up to 40 characters; the map drops non-ASCII ones |
| Latitude | unset | -90 to 90 |
| Longitude | unset | -180 to 180 |
| Height (m) | unset | -4000 to 10000 |

0, 0 counts as an unset location. A blank height is unset, and 0 is a real
height, kept apart by the "Show height" setting. The admin page
refuses to turn listing on without a location; if the Console does it anyway,
nothing is sent. A node never appears at 0, 0. An empty name means the
NomadNet name.

### Announce (new file `MapListing.h`)

- Destination `rnstransport.discovery.interface`, using the node's transport
  identity. The payload is a flags byte (0), a msgpack map and a 32-byte stamp,
  as in Python RNS `Discovery.py`.
- Contents: type `RNodeInterface`, transport on/off, transport identity,
  implementation `microReticulum`, firmware version, name, latitude,
  longitude, height, and the live frequency, bandwidth, spreading factor and
  coding rate.
- Stamp: proof-of-work at cost 16, Python RNS's default. The 5 KB work block
  is hashed as it is generated, not stored. The search runs from the main loop
  in slices of a few milliseconds so the node keeps relaying. The stamp is
  kept in memory until the contents change.
- Timing: about 11 minutes after a reboot, after a save, then every 12 hours.
  Never less than 10 minutes apart; a save sooner than that waits. The
  11 minutes is because the clock can go back up to 10 minutes on a reboot,
  and Reticulum ignores announces that look older than the last one.
- Only sends when listing is on, transport is enabled and the radio is up.

### Admin page (`Pages.h`, `RNode_Firmware.ino`)

- "Map Listing" link in the admin menu, opening `/page/map.mu`.
- `map.mu` is registered for the allowed list only, like the stats pages.
- It shows the form with current values, and the state: off, preparing,
  waiting to send, or time since the last announce.
- Saving checks every value first. If any is bad, nothing is saved and the
  page says which one. A decimal comma is accepted as well as a point.

### Clock fix

The library saves the clock as milliseconds but discards a saved value above
about 49.7 days as corrupt, so the next reboot restarts it from zero. Other
nodes then ignore all this node's announces, including the Shaolink page's,
until its old path expires (up to 7 days). The RAK4631's clock is at about day
38, so it could hit this around 10 January. The fix goes in the library:
raise the limit to 20 years. That needs a pinned microReticulum fork, as
already done for microStore. Don chose this over a workaround in the firmware.

## Calls made by Claude

- The limits, name length, 12-hour interval and stamp cost above.
- The clock fix is included because the listing depends on it.
- Built for every board that has the NomadNet pages; off by default.

## Verification

- Host tests: payload and stamp from the C++ code are accepted by the real
  Python RNS handler; coordinate parsing, including bad input; the clock limit.
- `wiscore_rak4631` builds and fits.
- On the board: save from `map.mu` over the radio with an allowed identity;
  settings survive a reboot; the official Python RNS on Don's Mac receives and
  validates the announce; pages still load while the stamp is being worked
  out; time to find the stamp is measured; no new memory faults.
- Appearing on rmap.world is checked last, and depends on a working internet
  route.
