#include <cassert>
#include <string>
#include "rover_wifi.h"
using namespace ggwifi;
static void rng(uint8_t* data, size_t length) {
  static uint8_t next = 0;
  while (length--) *data++ = ++next;
}
static std::string claim(WifiBridge& bridge, uint32_t now, const ClientAddr& ip, bool remote) {
  const auto result = bridge.handleClaim(now, ip, "1", remote);
  assert(result.statusCode == 200);
  const std::string json(result.body);
  return json.substr(12, kSessionTokenHexLen);
}
int main() {
  WifiBridge bridge(rng);
  const auto ip = ClientAddr::fromIPv4(1);
  const auto other = ClientAddr::fromIPv4(2);
  auto remote = [&](uint32_t now, const std::string& token, RemoteDrive direction, bool hold = false, bool stop = false) {
    return bridge.handleRemoteDrive(now, ip, "1", token.c_str(), direction, hold, stop).statusCode;
  };
  assert(remote(100, "", RemoteDrive::Forward) == 403);
  const auto first = claim(bridge, 100, ip, true);
  assert(bridge.remoteDrive(101) == RemoteDrive::None);
  assert(bridge.handleClaim(101, other, "1", true).statusCode == 409);
  assert(bridge.handleStart(101, ip, "1", first.c_str()).statusCode == 403);
  assert(remote(101, first, RemoteDrive::None, true) == 409);
  assert(remote(101, first, RemoteDrive::Forward) == 200);
  assert(bridge.remoteDrive(102) == RemoteDrive::Forward);
  assert(remote(102, first, RemoteDrive::Reverse) == 409);
  assert(remote(400, first, RemoteDrive::None, true) == 200);
  assert(bridge.remoteDrive(850) == RemoteDrive::Forward);
  assert(bridge.remoteDrive(851) == RemoteDrive::None);
  assert(remote(851, first, RemoteDrive::None, true) == 403);
  const auto second = claim(bridge, 852, ip, true);
  assert(first != second);
  assert(remote(853, second, RemoteDrive::Reverse) == 200);
  assert(bridge.remoteDrive(853) == RemoteDrive::Reverse);
  assert(remote(854, second, RemoteDrive::None, false, true) == 200);
  assert(bridge.remoteDrive(854) == RemoteDrive::None);
  assert(remote(855, second, RemoteDrive::Forward) == 403);
  const auto normal = claim(bridge, 856, ip, false);
  assert(bridge.handleHeartbeat(857, ip, "1", normal.c_str()).statusCode == 200);
  assert(remote(857, normal, RemoteDrive::Left) == 403);
  const auto third = claim(bridge, 858, ip, true);
  assert(bridge.handleStop("1").statusCode == 200);
  assert(remote(859, third, RemoteDrive::Right) == 403);
  assert(bridge.consumeCommands().stopRequested);
  StatusSnapshot fault;
  fault.state = kStateFault;
  bridge.publishSnapshot(fault);
  assert(bridge.handleClaim(860, ip, "1", true).statusCode == 409);
}
