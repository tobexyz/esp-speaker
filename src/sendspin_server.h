#pragma once

namespace sendspin_server {

constexpr int kPort = 8928;
constexpr const char* kPath = "/sendspin";

/// Starts the task that listens for a Sendspin server (it connects to this device, which is announced with mDNS) and serves it. Call when the network is up.
void start();
/// The public key of the device as the id the servers know it by (43 characters).
const char* clientId();
/// Ends the connection that is open (the pairing records changed): the server connects again and the session is keyed by what is stored now.
void dropConnection();

}  // namespace sendspin_server
