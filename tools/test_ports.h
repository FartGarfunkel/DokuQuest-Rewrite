// tools/test_ports.h — a test run's own block of network ports (test_net, test_net_realms). Several agents run these
// tests at once in their own worktrees: with a fixed port two runs met on one server (a guest joined the other run's
// host, a check heard the other run's players). Unless --port says, a run picks a block of ports no one is listening on,
// from a spread seeded by its process and the clock. Each port of the block is free for TCP and for UDP.
#pragma once
#include <chrono>
#include <cstdint>
#include <random>
#ifndef _WIN32
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace dq_test {

#ifndef _WIN32
inline bool portFree(int port) {
  for (int type : {SOCK_STREAM, SOCK_DGRAM}) {
    const int s = ::socket(AF_INET, type, 0);
    if (s < 0) return false;
    sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons((uint16_t)port); a.sin_addr.s_addr = htonl(INADDR_ANY);
    const bool ok = ::bind(s, (sockaddr*)&a, sizeof a) == 0;
    ::close(s);
    if (!ok) return false;
  }
  return true;
}
#endif

// the first port of `span` free ports in a row (fallback: the test's old fixed port)
inline int freePortBlock(int span, int fallback) {
#ifndef _WIN32
  std::mt19937 rng((uint32_t)::getpid() * 2654435761u ^ (uint32_t)std::chrono::steady_clock::now().time_since_epoch().count());
  for (int tries = 0; tries < 200; tries++) {
    const int base = 30000 + (int)(rng() % 1800) * 16;
    bool ok = true;
    for (int k = 0; k < span && ok; k++) ok = portFree(base + k);
    if (ok) return base;
  }
#else
  (void)span;
#endif
  return fallback;
}

} // namespace dq_test
