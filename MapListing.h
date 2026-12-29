// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.

// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
// GNU General Public License for more details.

// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <https://www.gnu.org/licenses/>.

#pragma once

// Lists this node on maps such as rmap.world, by announcing the LoRa interface
// as a discoverable interface. The settings are in Provisioning.cpp, the page
// that edits them is /page/map.mu in Pages.h, and the announce itself is
// built by MapAnnounce.h.

#include "Config.h"
#include "MapAnnounce.h"

#include <microReticulum/Destination.h>
#include <microReticulum/Identity.h>
#include <microReticulum/Reticulum.h>
#include <microReticulum/Transport.h>
#include <microReticulum/Utilities/OS.h>

#include <string>

extern char nomadnet_name[64];

// Settings, owned by Provisioning. 0, 0 means no location.
bool   map_listed = false;
char   map_name[MapAnnounce::NAME_MAX_LENGTH + 1] = "";
double map_latitude = 0;
double map_longitude = 0;
double map_height = 0;
bool   map_has_height = false;

namespace MapListing {

using RNS::Utilities::OS;

const uint32_t CHECK_INTERVAL_MS = 2000;
const uint32_t TRIES_PER_LOOP    = 32;    // keeps each pass to a few milliseconds

static uint64_t started_at = 0;
static uint64_t checked_at = 0;
static uint64_t search_started_at = 0;
static uint64_t announced_at = 0;
static bool     announced = false;
static bool     stamped = false;
static std::string current;               // what should be on the map now
static std::string last_announced;        // what was last sent
static MapAnnounce::StampSearch search;
static RNS::Destination destination = {RNS::Type::NONE};

inline bool hasLocation() { return map_latitude != 0 || map_longitude != 0; }

// Heights stored before there was a "Show height" setting count as set
inline bool hasHeight() { return map_has_height || map_height != 0; }

// The listing's own name, or the NomadNet name if that is empty
inline std::string name() {
  std::string out;
  for (const char* c = map_name[0] ? map_name : nomadnet_name; *c && out.size() < MapAnnounce::NAME_MAX_LENGTH; c++) {
    if (MapAnnounce::validNameChar(*c)) out += *c;
  }
  return out;
}

inline bool ready() {
  return map_listed && hasLocation() && radio_online && RNS::Reticulum::transport_enabled() && RNS::Transport::identity();
}

static std::string describe() {
  MapAnnounce::Info info;
  info.transport = RNS::Reticulum::transport_enabled();
  RNS::Bytes id = RNS::Transport::identity().hash();
  if (id.size() == sizeof(info.transport_id)) memcpy(info.transport_id, id.data(), id.size());
  info.version   = std::to_string(MAJ_VERS) + "." + std::to_string(MIN_VERS);
  info.name      = name();
  info.latitude  = map_latitude;
  info.longitude = map_longitude;
  info.has_height = hasHeight();
  info.height    = map_height;
  info.frequency = lora_freq;
  info.bandwidth = lora_bw;
  info.sf        = lora_sf;
  info.cr        = lora_cr;
  info.destination_cost  = RNS::Transport::stamp_destination_cost();
  info.path_request_cost = RNS::Transport::stamp_pr_cost();
  return MapAnnounce::packInfo(info);
}

static void announce() {
  if (!destination) {
    destination = RNS::Destination(RNS::Transport::identity(), RNS::Type::Destination::IN, RNS::Type::Destination::SINGLE, "rnstransport", "discovery.interface");
  }
  std::string data = MapAnnounce::appData(current, search.stamp());
  NOTICEF("Announcing map listing \"%s\" at destination <%s>", name().c_str(), destination.hash().toHex().c_str());
  destination.announce(RNS::Bytes((const uint8_t*)data.data(), data.size()));
  announced = true;
  announced_at = OS::ltime();
  last_announced = current;
}

static void update() {
  uint64_t now = OS::ltime();
  if (!ready()) {
    // Announce again when it is turned back on
    if (!map_listed) last_announced.clear();
    return;
  }

  if (current.empty() || now - checked_at >= CHECK_INTERVAL_MS) {
    checked_at = now;
    std::string latest = describe();
    if (latest != current) {
      current = latest;
      stamped = false;
      search_started_at = now;
      search.start(current, RNS::Cryptography::random(MapAnnounce::STAMP_SIZE).data());
    }
  }

  if (!stamped) {
    stamped = search.step(TRIES_PER_LOOP);
    if (stamped) NOTICEF("Map listing stamp found in %lu ms", (unsigned long)(OS::ltime() - search_started_at));
    return;
  }

  if (MapAnnounce::announceDue(now - started_at, announced, now - announced_at, current != last_announced)) announce();
}

// Call once Reticulum has started
void begin() { started_at = OS::ltime(); }

// Call from the main loop
void loop() {
  // Reticulum can call the main loop while it is busy sending
  static bool busy = false;
  if (busy || started_at == 0) return;
  busy = true;
  try { update(); }
  catch (const std::exception& e) { ERRORF("Map listing failed: %s", e.what()); }
  busy = false;
}

static std::string duration(uint64_t ms) {
  unsigned long minutes = (unsigned long)(ms / 60000);
  if (minutes < 1) return "less than a minute";
  if (minutes < 120) return std::to_string(minutes) + (minutes == 1 ? " minute" : " minutes");
  return std::to_string(minutes / 60) + " hours";
}

// One line for the admin page
std::string status() {
  uint64_t now = OS::ltime();
  if (!map_listed) return "Not listed.";
  if (!hasLocation()) return "Not sending: no location is set.";
  if (!ready()) return "Not sending: the radio or transport is off.";
  std::string sent = announced ? "Last announced " + duration(now - announced_at) + " ago." : "Not announced since the last restart.";
  if (!stamped || describe() != current) return "Preparing the announce. " + sent;
  if (current == last_announced) return sent;
  uint64_t since  = announced ? now - announced_at : now - started_at;
  uint64_t needed = announced ? MapAnnounce::MIN_INTERVAL_MS : MapAnnounce::BOOT_WAIT_MS;
  return "Announcing in " + duration(since < needed ? needed - since : 0) + ". " + sent;
}

}
