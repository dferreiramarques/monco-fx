// Pedalboard: what the plugin and its UI share. The pedals come from the monco-fx engine's registry.
//
// Parameters (their indices never move, so automation and saved sessions keep working when the
// engine gains pedals or parameters):
//   0                  Bypass (the whole board)
//   1 + 16*p           pedal p (registry order) on/off
//   1 + 16*p + 1 + i   engine parameter i of pedal p; slots past the pedal's parameters are hidden
//
// The chain (which pedals are on the board, in the order the sound goes through them) is the
// state "chain": pedal ids separated by commas, as in Kerf's projects. A pedal off the board keeps
// its settings. Each pedal can be on the board once.
#pragma once
#include "../../engine/Pedal.hpp"
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace pb {

// The Pedalboard's version: getVersion() and what the controller and the phone app are told
#define PB_VERSION_MAJOR 0
#define PB_VERSION_MINOR 4
#define PB_VERSION_PATCH 0
#define PB_VERSION_STRING "0.4.0"

static const int kSlots = 16;        // On + up to 15 engine parameters per pedal
static const int kMaxPedals = 15;    // the chain travels to the audio thread as 15 nibbles
static const int kBypass = 0;

inline int pedalCount() { const int n = mfx::registryCount(); return n < kMaxPedals ? n : kMaxPedals; }
inline int paramCount() { return 1 + kSlots * pedalCount(); }   // new pedals are appended
inline int onIndex(int pedal) { return 1 + kSlots * pedal; }
inline int paramIndex(int pedal, int i) { return onIndex(pedal) + 1 + i; }
inline int pedalOf(int index) { return index < 1 ? -1 : (index - 1) / kSlots; }
inline int slotOf(int index) { return index < 1 ? -1 : (index - 1) % kSlots; }   // 0 = On

// Kerf's own pedals start on (their Mix at 0 leaves the sound untouched); the monco ones start off.
inline bool defaultOn(int pedal) {
    const mfx::PedalInfo* info = mfx::registryInfo(pedal);
    return info && std::strcmp(info->group, "Kerf") == 0;
}

// The board in Kerf's usual order
static const char* const kDefaultChain = "kerf.comp,kerf.drive,kerf.bits,monco.greenringer,monco.valvechannel,monco.kappa60,kerf.reverb";

struct Chain {
    int n = 0;
    int8_t order[kMaxPedals] = {};
    bool has(int p) const { for (int i = 0; i < n; ++i) if (order[i] == p) return true; return false; }
    int indexOf(int p) const { for (int i = 0; i < n; ++i) if (order[i] == p) return i; return -1; }
    void add(int p) { if (p >= 0 && p < pedalCount() && !has(p) && n < kMaxPedals) order[n++] = (int8_t)p; }
    void remove(int p) {
        int k = 0;
        for (int i = 0; i < n; ++i) if (order[i] != p) order[k++] = order[i];
        n = k;
    }
    void insert(int p, int at) {   // put p at position `at`, moving it if it is already there
        remove(p);
        if (n >= kMaxPedals || p < 0 || p >= pedalCount()) return;
        if (at < 0) at = 0;
        if (at > n) at = n;
        for (int i = n; i > at; --i) order[i] = order[i - 1];
        order[at] = (int8_t)p; ++n;
    }
};

inline int pedalById(const char* id, size_t len) {
    for (int p = 0; p < pedalCount(); ++p) {
        const char* s = mfx::registryInfo(p)->id;
        if (std::strlen(s) == len && std::strncmp(s, id, len) == 0) return p;
    }
    return -1;
}

// Unknown ids and repeats are dropped
inline Chain parseChain(const char* s) {
    Chain c;
    while (s && *s) {
        const char* end = std::strchr(s, ',');
        const size_t len = end ? (size_t)(end - s) : std::strlen(s);
        c.add(pedalById(s, len));
        s = end ? end + 1 : nullptr;
    }
    return c;
}

inline void formatChain(const Chain& c, char* out, size_t cap) {
    size_t k = 0;
    if (cap) out[0] = 0;
    for (int i = 0; i < c.n; ++i) {
        const int w = std::snprintf(out + k, cap - k, "%s%s", i ? "," : "", mfx::registryInfo(c.order[i])->id);
        if (w < 0 || (size_t)w >= cap - k) break;
        k += (size_t)w;
    }
}

// For the audio thread: one nibble per position, 0xF ends the list
inline uint64_t encodeChain(const Chain& c) {
    uint64_t v = ~(uint64_t)0;
    for (int i = 0; i < c.n; ++i) {
        v &= ~((uint64_t)0xF << (4 * i));
        v |= (uint64_t)(c.order[i] & 0xF) << (4 * i);
    }
    return v;
}
inline Chain decodeChain(uint64_t v) {
    Chain c;
    for (int i = 0; i < kMaxPedals; ++i) {
        const int p = (int)((v >> (4 * i)) & 0xF);
        if (p == 0xF) break;
        c.order[c.n++] = (int8_t)p;
    }
    return c;
}

} // namespace pb
