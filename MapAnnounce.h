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

// Builds Reticulum's discoverable interface announce, which is how nodes get
// onto maps such as rmap.world. The format follows RNS/Discovery.py.
//
// Nothing here depends on Arduino or microReticulum, so that it can be tested
// on a computer against the Python code: tests/test_map_announce.py

#include <SHA256.h>
#include <HKDF.h>

#include <stdint.h>
#include <string.h>
#include <string>

namespace MapAnnounce {

const uint8_t  STAMP_COST       = 16;   // leading zero bits; Python RNS's default
const uint8_t  WORKBLOCK_ROUNDS = 20;
const size_t   STAMP_SIZE       = 32;
const size_t   NAME_MAX_LENGTH  = 40;

// The saved clock can go back up to 10 minutes on a reboot, and Reticulum
// ignores announces that look older than the last one, so wait that out.
const uint64_t BOOT_WAIT_MS     = 11ULL * 60 * 1000;
const uint64_t MIN_INTERVAL_MS  = 10ULL * 60 * 1000;
const uint64_t INTERVAL_MS      = 12ULL * 60 * 60 * 1000;

struct Info {
  bool        transport = false;
  uint8_t     transport_id[16] = {0};
  std::string version;
  std::string name;
  double      latitude = 0;
  double      longitude = 0;
  bool        has_height = false;
  double      height = 0;
  uint32_t    frequency = 0;
  uint32_t    bandwidth = 0;
  uint8_t     sf = 0;
  uint8_t     cr = 0;
};

// Just enough msgpack for packInfo(). Kept out of line to save flash.
__attribute__((noinline)) inline void packKey(std::string& out, uint8_t key) {
  if (key > 0x7f) out += (char)0xcc;
  out += (char)key;
}
__attribute__((noinline)) inline void packString(std::string& out, uint8_t key, const std::string& value) {
  packKey(out, key);
  if (value.size() < 32) out += (char)(0xa0 | value.size());
  else { out += (char)0xd9; out += (char)value.size(); }
  out += value;
}
__attribute__((noinline)) inline void packUint(std::string& out, uint8_t key, uint32_t value) {
  packKey(out, key);
  if (value < 128) { out += (char)value; return; }
  out += (char)0xce;
  for (int shift = 24; shift >= 0; shift -= 8) out += (char)(value >> shift);
}
__attribute__((noinline)) inline void packDouble(std::string& out, uint8_t key, double value) {
  uint64_t bits;
  static_assert(sizeof(bits) == sizeof(value), "double must be 64 bits");
  memcpy(&bits, &value, sizeof(bits));
  packKey(out, key);
  out += (char)0xcb;
  for (int shift = 56; shift >= 0; shift -= 8) out += (char)(bits >> shift);
}

inline std::string packInfo(const Info& info) {
  std::string out;
  out += (char)0x8d;  // map with 13 entries
  packString(out, 0x00, "RNodeInterface");
  packKey(out, 0x01); out += (char)(info.transport ? 0xc3 : 0xc2);
  packKey(out, 0xfe); out += (char)0xc4; out += (char)sizeof(info.transport_id);
  out.append((const char*)info.transport_id, sizeof(info.transport_id));
  packString(out, 0xfd, "microReticulum");
  packString(out, 0xfc, info.version);
  packString(out, 0xff, info.name);
  packDouble(out, 0x03, info.latitude);
  packDouble(out, 0x04, info.longitude);
  if (info.has_height) packDouble(out, 0x05, info.height);
  else { packKey(out, 0x05); out += (char)0xc0; }
  packUint(out, 0x09, info.frequency);
  packUint(out, 0x0a, info.bandwidth);
  packUint(out, 0x0b, info.sf);
  packUint(out, 0x0c, info.cr);
  return out;
}

// The announce's app_data: flags (not signed, not encrypted), info, stamp
inline std::string appData(const std::string& packed, const uint8_t* stamp) {
  std::string out(1, '\0');
  out += packed;
  out.append((const char*)stamp, STAMP_SIZE);
  return out;
}

// Finds a proof-of-work stamp a little at a time. The 5 KB work block is
// hashed as it is generated, and that hash state is reused for every try.
class StampSearch {
public:
  void start(const std::string& packed, const uint8_t seed[STAMP_SIZE]) {
    SHA256 sha;
    sha.update(packed.data(), packed.size());
    sha.finalize(_material, sizeof(_material));
    memcpy(_stamp, seed, STAMP_SIZE);
    _workblock.reset();
    _round = 0;
    _found = false;
  }

  // Does one round of the work block or up to `tries` tries. True once found.
  bool step(uint32_t tries) {
    if (_found) return true;
    if (_round < WORKBLOCK_ROUNDS) {
      addRound();
      return false;
    }
    uint8_t hash[32];
    while (tries-- > 0) {
      for (size_t i = 0; i < STAMP_SIZE && ++_stamp[i] == 0; i++) {}
      SHA256 sha(_workblock);
      sha.update(_stamp, STAMP_SIZE);
      sha.finalize(hash, sizeof(hash));
      static_assert(STAMP_COST == 16, "the check below is for 16 bits");
      if (hash[0] == 0 && hash[1] == 0) return _found = true;
    }
    return false;
  }

  const uint8_t* stamp() const { return _stamp; }

private:
  void addRound() {
    uint8_t salt[32];
    SHA256 sha;
    sha.update(_material, sizeof(_material));
    sha.update(&_round, 1);  // msgpack of a number under 128 is the byte itself
    sha.finalize(salt, sizeof(salt));
    HKDF<SHA256> hkdf;
    hkdf.setKey(_material, sizeof(_material), salt, sizeof(salt));
    uint8_t block[256];
    hkdf.extract(block, sizeof(block));
    _workblock.update(block, sizeof(block));
    _round++;
  }

  SHA256  _workblock;
  uint8_t _material[32];
  uint8_t _stamp[STAMP_SIZE];
  uint8_t _round = 0;
  bool    _found = false;
};

// Whether to announce now. `since_ms` is the time since the last announce.
inline bool announceDue(uint64_t uptime_ms, bool announced, uint64_t since_ms, bool changed) {
  if (!announced) return uptime_ms >= BOOT_WAIT_MS;
  return since_ms >= (changed ? MIN_INTERVAL_MS : INTERVAL_MS);
}

// Reads a plain decimal number, with a point or a comma. Up to 15 digits, which
// a double holds exactly. Avoids strtod, which costs 5 KB of flash.
inline bool parseNumber(const std::string& text, double min, double max, double& value) {
  size_t first = text.find_first_not_of(" \t\r\n");
  if (first == std::string::npos) return false;
  std::string number = text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
  bool point = false, negative = false;
  int digits = 0;
  uint64_t whole = 0, scale = 1;
  for (size_t i = 0; i < number.size(); i++) {
    char c = number[i];
    if (c >= '0' && c <= '9') {
      if (++digits > 15) return false;
      whole = whole * 10 + (c - '0');
      if (point) scale *= 10;
    }
    else if ((c == '.' || c == ',') && !point) point = true;
    else if ((c == '-' || c == '+') && i == 0) negative = (c == '-');
    else return false;
  }
  if (digits == 0) return false;
  double parsed = (double)whole / (double)scale;
  if (negative) parsed = -parsed;
  if (parsed < min || parsed > max) return false;
  value = parsed;
  return true;
}

// Up to 6 decimals (about 10 cm). Avoids printf, which may lack float support.
inline std::string formatNumber(double value) {
  bool negative = value < 0;
  uint64_t scaled = (uint64_t)((negative ? -value : value) * 1e6 + 0.5);
  std::string out = std::to_string((unsigned long)(scaled / 1000000));
  std::string decimals = std::to_string((unsigned long)(scaled % 1000000));
  decimals.insert(0, 6 - decimals.size(), '0');
  decimals.erase(decimals.find_last_not_of('0') + 1);
  if (!decimals.empty()) out += "." + decimals;
  return (negative && scaled > 0) ? "-" + out : out;
}

// Plain ASCII (the map drops anything else), without the characters that
// would break the form on the admin page
inline bool validNameChar(char c) {
  return c >= ' ' && c <= '~' && c != '`' && c != '<' && c != '>';
}
inline bool validName(const std::string& name) {
  if (name.size() > NAME_MAX_LENGTH) return false;
  for (char c : name) if (!validNameChar(c)) return false;
  return true;
}

}
