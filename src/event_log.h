// A short log of what happens (connections, stream start and end, why a connection ended, underruns), kept in memory and shown on the web page: the serial
// cable is not always at hand when a speaker misbehaves.
#pragma once
#include <string>
#include <vector>

namespace event_log {

/// Call once from setup() before anything else logs.
void begin();
/// Adds a line (printf style, at most about 110 characters), with the uptime; it is also printed on the serial port. Thread safe.
void add(const char* format, ...) __attribute__((format(printf, 1, 2)));
/// The last lines, oldest first.
std::vector<std::string> lines();

}  // namespace event_log
