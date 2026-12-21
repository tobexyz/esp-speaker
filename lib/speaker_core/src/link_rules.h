// When a second server may take the place of the one that is connected. The speaker serves one server at a time and turns a second one away, but a server that
// vanished (it was restarted or lost its power) leaves a connection that nobody closes: its end is noticed only after the idle limit of the session, and the
// server that comes back would be turned away for half a minute. A connection that has been silent for more than two clock intervals of the server (3 s each)
// is given up when another server knocks; so is one that is active but asks for no playback, because a server that wants to play must not be turned away by
// one that only watches.
#pragma once
#include <cstdint>

namespace spk {

constexpr uint32_t kStaleAfterMs = 8000;

constexpr bool connectionIsStale(uint32_t silentMs) { return silentMs > kStaleAfterMs; }

/// @param someoneWaits a second connection is waiting to be accepted
/// @param silentMs how long nothing has been received on the connection that is served
/// @param active the connection that is served has finished its handshake and activation
/// @param playback it asked for playback (a server that only keeps a connection open, as the phone does to show the state, does not): then a server that wants to
/// play takes its place, one that plays is not thrown out
constexpr bool newConnectionTakesOver(bool someoneWaits, uint32_t silentMs, bool active, bool playback) {
    return someoneWaits && (connectionIsStale(silentMs) || (active && !playback));
}

}  // namespace spk
