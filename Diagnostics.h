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

// Why the board last restarted, for the admin's General page. nRF52 only.
//
// Build with -DURTN_DIAGNOSTICS to also log what is using the memory pool.

#include <Arduino.h>
#include <nrf_sdm.h>
#include <nrf_soc.h>
#include <stdint.h>
#include <string.h>

namespace Diagnostics {

// Kept in GPREGRET2, a register that survives a restart but not a power cut
const uint8_t RESTART_OUT_OF_MEMORY = 0xA1;
const uint8_t RESTART_CRASH         = 0xA2;
const uint8_t RESTART_RADIO         = 0xA3;

static uint8_t restart_note = 0;

// The Bluetooth stack owns the power registers while it is running
static void writeNote(uint8_t note) {
  uint8_t bluetooth = 0;
  sd_softdevice_is_enabled(&bluetooth);
  if (bluetooth) {
    sd_power_gpregret_clr(1, 0xFF);
    sd_power_gpregret_set(1, note);
  }
  else NRF_POWER->GPREGRET2 = note;
}

// Call first thing at startup, before Bluetooth
void begin() {
  restart_note = NRF_POWER->GPREGRET2;
  NRF_POWER->GPREGRET2 = 0;
}

void noteRestart(uint8_t note) { writeNote(note); }

#ifdef URTN_DIAGNOSTICS
void sample();
#endif

// Call after each log message. The library logs this one just before it restarts
// the board.
void checkLog(const char* msg) {
#ifdef URTN_DIAGNOSTICS
  sample();
#endif
  if (strstr(msg, "OUT OF MEMORY") == nullptr) return;
  writeNote(RESTART_OUT_OF_MEMORY);
  delay(50);    // let the message out over USB
}

const char* restartReason() {
  switch (restart_note) {
    case RESTART_OUT_OF_MEMORY: return "out of memory";
    case RESTART_CRASH:         return "crash (uncaught error)";
    case RESTART_RADIO:         return "radio failed to send";
  }
  uint32_t reason = readResetReason();
  if (reason & POWER_RESETREAS_DOG_Msk)      return "stopped responding (watchdog)";
  if (reason & POWER_RESETREAS_LOCKUP_Msk)   return "processor lockup";
  if (reason & POWER_RESETREAS_SREQ_Msk)     return "restarted by software";
  if (reason & POWER_RESETREAS_RESETPIN_Msk) return "reset button";
  if (reason == 0)                           return "power on";
  return "other";
}

}

#ifdef URTN_DIAGNOSTICS
#include <microReticulum/Identity.h>
#include <microReticulum/Transport.h>
#include <microReticulum/Utilities/Memory.h>

namespace Diagnostics {

const uint16_t SIZES[] = {16, 24, 32, 48, 64, 96, 128, 256, 512, 1024, 65535};
const uint8_t  SIZE_COUNT = sizeof(SIZES) / sizeof(SIZES[0]);

struct Usage {
  uint32_t used = 0, free = 0, largest = 0, blocks = 0;
  uint16_t count[SIZE_COUNT] = {0};
  uint32_t bytes[SIZE_COUNT] = {0};
};

static uint32_t lowest_free = UINT32_MAX;
static uint32_t logged_at = 0;
static uint32_t sizes_logged_at = 0;

static void walk(void* ptr, size_t size, int used, void* user) {
  Usage& usage = *(Usage*)user;
  if (!used) {
    usage.free += size;
    if (size > usage.largest) usage.largest = size;
    return;
  }
  usage.used += size;
  usage.blocks++;
  uint8_t i = 0;
  while (size > SIZES[i]) i++;
  usage.count[i]++;
  usage.bytes[i] += size;
}

// Catches the low points between snapshots, such as while a page is being sent
void sample() {
  auto& pool = RNS::Utilities::Memory::heap_pool_info;
  if (pool.tlsf == nullptr) return;
  Usage u;
  tlsf_walk_pool(tlsf_get_pool(pool.tlsf), walk, &u);
  if (u.free < lowest_free) lowest_free = u.free;
}

// Uses printf-style logging only, so that measuring doesn't use the pool
void snapshot(const char* stage, bool sizes) {
  auto& pool = RNS::Utilities::Memory::heap_pool_info;
  Usage u;
  if (pool.tlsf != nullptr) tlsf_walk_pool(tlsf_get_pool(pool.tlsf), walk, &u);
  if (pool.tlsf != nullptr && u.free < lowest_free) lowest_free = u.free;
  uint32_t low = lowest_free;
  lowest_free = u.free;   // the lowest since the last snapshot
  NOTICEF("DIAG %s up=%lu used=%lu free=%lu low=%lu max=%lu blocks=%lu heap=%lu", stage, (unsigned long)(millis() / 1000),
    (unsigned long)u.used, (unsigned long)u.free, (unsigned long)low, (unsigned long)u.largest, (unsigned long)u.blocks,
    (unsigned long)RNS::Utilities::Memory::heap_available());
  if (!sizes) return;
  char line[200];
  int n = 0;
  for (uint8_t i = 0; i < SIZE_COUNT && n < (int)sizeof(line); i++) {
    n += snprintf(line + n, sizeof(line) - n, " %u:%u/%lu", SIZES[i], u.count[i], (unsigned long)u.bytes[i]);
  }
  NOTICEF("DIAG sizes%s", line);
}

static void lists() {
  using T = RNS::Transport;
  unsigned queued = 0;
  for (auto& interface : T::get_interfaces()) queued += interface.announce_queue().size();
  NOTICEF("DIAG lists paths=%u known=%u announces=%u held=%u queued=%u reverse=%u receipts=%u links=%u pending=%u active=%u",
    (unsigned)T::new_path_table().size(), (unsigned)RNS::Identity::known_destinations().size(), (unsigned)T::announce_table().size(),
    (unsigned)T::held_announces().size(), queued, (unsigned)T::reverse_table().size(), (unsigned)T::receipts().size(),
    (unsigned)T::link_table().size(), (unsigned)T::pending_links().size(), (unsigned)T::active_links().size());
  NOTICEF("DIAG lists2 hashes=%u requests=%u discovery=%u local=%u tags=%u rates=%u tunnels=%u destinations=%u rx=%u tx=%u",
    (unsigned)T::packet_hashlist().size(), (unsigned)T::path_requests().size(), (unsigned)T::discovery_path_requests().size(),
    (unsigned)T::pending_local_path_requests().size(), (unsigned)T::discovery_pr_tags().size(), (unsigned)T::announce_rate_table().size(),
    (unsigned)T::tunnels().size(), (unsigned)T::destinations().size(), (unsigned)T::packets_received(), (unsigned)T::packets_sent());
}

// Call from the main loop
void loop() {
  uint32_t now = millis();
  if (now - logged_at < 5000) return;
  logged_at = now;
  bool sizes = now - sizes_logged_at >= 30000;
  if (sizes) sizes_logged_at = now;
  snapshot("loop", sizes);
  lists();
}

}
#endif
