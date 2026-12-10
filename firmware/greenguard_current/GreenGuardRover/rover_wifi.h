#pragma once

// GreenGuard Rover Wi-Fi SoftAP + ESP-IDF esp_http_server bridge.
// Runs HTTP handlers in esp_http_server's own task and exchanges data with the
// main control loop solely through a synchronized mailbox and snapshot.

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "guidance_wire.h"

#if defined(ARDUINO) && (defined(ESP32) || defined(ARDUINO_ARCH_ESP32)) && !defined(ROVER_WIFI_HOST_SIM)
#define ROVER_WIFI_ESP32 1
#else
#define ROVER_WIFI_ESP32 0
#endif

#if ROVER_WIFI_ESP32
#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_http_server.h>
#include <esp_system.h>
#if __has_include(<esp_random.h>)
#include <esp_random.h>
#endif
#include <freertos/FreeRTOS.h>
#include <lwip/sockets.h>
#else
#include <mutex>
#endif

namespace ggwifi {

static constexpr uint32_t kGuidanceFreshMs = 350;
static constexpr uint32_t kSonarFreshMs = 500;
static constexpr uint16_t kMinimumPathConfidence = 300;
static constexpr uint32_t kOperatorLeaseMs = 1500;
static constexpr uint32_t kRemoteHoldMs = 450;
static constexpr size_t kMaxPathBodyBytes = 80;
static constexpr size_t kSessionTokenHexLen = 32;

static constexpr uint8_t kSourceNone = 0;
static constexpr uint8_t kSourceUart = 1;
static constexpr uint8_t kSourceWifi = 2;

static constexpr uint8_t kStateStopped = 0;
static constexpr uint8_t kStateRowComplete = 5;
static constexpr uint8_t kStateFault = 6;

enum class MotorTest : uint8_t { None, LeftForward, LeftReverse, RightForward, RightReverse };
enum class RemoteDrive : uint8_t { None, Forward, Reverse, Left, Right };

inline bool isAgeWithin(uint32_t nowMs, uint32_t thenMs, uint32_t maxAgeMs) {
  const uint32_t diff = static_cast<uint32_t>(nowMs - thenMs);
  // A task can sample now just before a newer snapshot is published on the other core.
  if (diff >= UINT32_MAX - 20) return true;
  return diff <= maxAgeMs;
}

struct ClientAddr {
  uint8_t bytes[16] = {};
  uint8_t len = 0;
  bool valid = false;

  bool equals(const ClientAddr& other) const {
    if (!valid || !other.valid || len != other.len || len == 0) return false;
    return memcmp(bytes, other.bytes, len) == 0;
  }

  static ClientAddr fromIPv4(uint32_t ipv4NetworkOrder) {
    ClientAddr addr;
    addr.len = 4;
    addr.valid = true;
    memcpy(addr.bytes, &ipv4NetworkOrder, 4);
    return addr;
  }
};

struct StatusSnapshot {
  uint8_t state = kStateStopped;
  uint8_t completedPasses = 0;
  uint8_t source = kSourceNone;
  bool haltedByCommand = false;
  bool inMotion = false;
  RemoteDrive remoteDrive = RemoteDrive::None;

  bool guidanceSeen = false;
  uint32_t guidanceAtMs = 0;
  uint16_t confidence = 0;
  uint16_t greenPermille = 0;

  bool leftSampled = false;
  bool leftEcho = false;
  uint32_t leftAtMs = 0;
  float leftCm = -1.0f;

  bool rightSampled = false;
  bool rightEcho = false;
  uint32_t rightAtMs = 0;
  float rightCm = -1.0f;
};

struct WifiPathDelivery {
  bool hasUpdate = false;
  bool freshnessBreakOccurred = false;
  ggwire::Guidance guidance;
  uint32_t rxMs = 0;
};

struct WifiCommandDelivery {
  bool stopRequested = false;
  uint32_t startLease = 0;
  MotorTest motorTest = MotorTest::None;
  uint32_t motorTestLease = 0;
};

struct HttpResult {
  uint16_t statusCode = 200;
  const char* contentType = "application/json; charset=utf-8";
  char body[512] = {};
};

inline bool constantTimeEquals(const char* a, const char* b, size_t len) {
  if (!a || !b) return false;
  uint8_t diff = 0;
  for (size_t i = 0; i < len; ++i) {
    diff |= static_cast<uint8_t>(a[i]) ^ static_cast<uint8_t>(b[i]);
  }
  return diff == 0;
}

inline bool isValidClientHeader(const char* value) {
  return value != nullptr && strcmp(value, "1") == 0;
}

inline const char* sourceName(uint8_t source) {
  switch (source) {
    case kSourceWifi:
      return "wifi";
    case kSourceUart:
      return "uart";
    default:
      return "none";
  }
}

inline void formatSonarJsonValue(bool sampled, bool echo, uint32_t atMs, float cm,
                                 uint32_t nowMs, char* out, size_t capacity) {
  if (!sampled || !echo || !isAgeWithin(nowMs, atMs, kSonarFreshMs) || !isfinite(cm) || cm < 0.0f) {
    snprintf(out, capacity, "null");
    return;
  }
  snprintf(out, capacity, "%.1f", static_cast<double>(cm));
}

inline void generateRandomBytesDefault(uint8_t* out, size_t len) {
#if ROVER_WIFI_ESP32
  esp_fill_random(out, len);
#else
  static uint64_t fallbackState = 0x9E3779B97F4A7C15ULL;
  for (size_t i = 0; i < len; ++i) {
    fallbackState ^= fallbackState >> 12;
    fallbackState ^= fallbackState << 25;
    fallbackState ^= fallbackState >> 27;
    out[i] = static_cast<uint8_t>((fallbackState * 0x2545F4914F6CDD1DULL) >> 56);
  }
#endif
}

inline void generateSessionHex(char out[kSessionTokenHexLen + 1],
                               void (*rngFn)(uint8_t*, size_t) = nullptr) {
  static constexpr char kHex[] = "0123456789abcdef";
  uint8_t raw[16] = {};
  if (rngFn) {
    rngFn(raw, sizeof(raw));
  } else {
    generateRandomBytesDefault(raw, sizeof(raw));
  }
  for (size_t i = 0; i < sizeof(raw); ++i) {
    out[i * 2] = kHex[(raw[i] >> 4) & 0x0F];
    out[i * 2 + 1] = kHex[raw[i] & 0x0F];
  }
  out[kSessionTokenHexLen] = '\0';
}

class WifiBridge {
 public:
  using RandomBytesFn = void (*)(uint8_t*, size_t);

  explicit WifiBridge(RandomBytesFn rngFn = nullptr) : rngFn_(rngFn) {}

  void publishSnapshot(const StatusSnapshot& snap) {
    LockGuard lock(mutex_);
    snapshot_ = snap;
  }

  WifiPathDelivery consumePathUpdate() {
    LockGuard lock(mutex_);
    WifiPathDelivery delivery;
    if (!pendingPathUpdate_) return delivery;
    delivery.hasUpdate = true;
    delivery.freshnessBreakOccurred = freshnessBreakLatched_;
    delivery.guidance = latestGuidance_;
    delivery.rxMs = latestPathRxMs_;
    pendingPathUpdate_ = false;
    freshnessBreakLatched_ = false;
    return delivery;
  }

  WifiCommandDelivery consumeCommands() {
    LockGuard lock(mutex_);
    WifiCommandDelivery cmd;
    cmd.stopRequested = pendingStop_;
    if (!pendingStop_) {
      cmd.startLease = pendingStartLease_;
      cmd.motorTest = pendingMotorTest_;
      cmd.motorTestLease = leaseEpoch_;
    }
    pendingStop_ = false;
    pendingStartLease_ = 0;
    pendingMotorTest_ = MotorTest::None;
    return cmd;
  }

  bool isLeaseActive(uint32_t nowMs, uint32_t epoch) const {
    LockGuard lock(mutex_);
    return epoch == leaseEpoch_ && !remoteLease_ && leaseFreshLocked(nowMs);
  }

  RemoteDrive remoteDrive(uint32_t nowMs) const {
    LockGuard lock(mutex_);
    return remoteLease_ && leaseFreshLocked(nowMs) ? remoteDrive_ : RemoteDrive::None;
  }

  void cancelRemoteDrive() {
    LockGuard lock(mutex_);
    cancelRemoteLocked();
  }

  HttpResult handleInfo(bool rootPath) const {
    HttpResult res;
    res.statusCode = 200;
    res.contentType = "text/plain; charset=utf-8";
    snprintf(res.body, sizeof(res.body),
             "%s\n"
             "GET  /remote             - Full-power Wi-Fi remote control\n"
             "GET  /api/status         - Rover state JSON\n"
             "POST /api/path           - GG1 guidance line (X-GreenGuard-Client: 1)\n"
             "POST /api/main/claim     - Claim 1500ms operator lease (X-GreenGuard-Client: 1)\n"
             "POST /api/main/heartbeat - Refresh lease (X-GreenGuard-Client: 1, X-GreenGuard-Session)\n"
             "POST /api/start          - Start row pass (Client + Session headers)\n"
             "POST /api/stop           - Stop rover immediately (X-GreenGuard-Client: 1)\n",
             rootPath ? "GreenGuard Rover HTTP Bridge" : "GreenGuard Rover API Info");
    return res;
  }

  HttpResult handleStatus(uint32_t nowMs) const {
    StatusSnapshot snap;
    {
      LockGuard lock(mutex_);
      snap = snapshot_;
    }

    const bool guidanceFresh =
        snap.guidanceSeen && isAgeWithin(nowMs, snap.guidanceAtMs, kGuidanceFreshMs);
    const uint16_t confidence = guidanceFresh ? snap.confidence : 0;
    const uint16_t green = guidanceFresh ? snap.greenPermille : 0;

    const bool leftSampleFresh =
        snap.leftSampled && isAgeWithin(nowMs, snap.leftAtMs, kSonarFreshMs);
    const bool rightSampleFresh =
        snap.rightSampled && isAgeWithin(nowMs, snap.rightAtMs, kSonarFreshMs);
    const bool readyToStart =
        guidanceFresh && leftSampleFresh && rightSampleFresh &&
        confidence >= kMinimumPathConfidence &&
        (snap.state == kStateStopped || snap.state == kStateRowComplete) &&
        snap.source == kSourceWifi && !snap.inMotion;

    char leftBuf[20];
    char rightBuf[20];
    formatSonarJsonValue(snap.leftSampled, snap.leftEcho, snap.leftAtMs, snap.leftCm,
                         nowMs, leftBuf, sizeof(leftBuf));
    formatSonarJsonValue(snap.rightSampled, snap.rightEcho, snap.rightAtMs, snap.rightCm,
                         nowMs, rightBuf, sizeof(rightBuf));

    HttpResult res;
    res.statusCode = 200;
    res.contentType = "application/json; charset=utf-8";
    snprintf(res.body, sizeof(res.body),
             "{\"state\":%u,\"leftCm\":%s,\"rightCm\":%s,\"confidence\":%u,\"green\":%u,"
             "\"guidanceFresh\":%s,\"readyToStart\":%s,\"minimumConfidence\":%u,\"completedPasses\":%u,"
             "\"source\":\"%s\",\"haltedByCommand\":%s,\"remoteDrive\":%u}",
             static_cast<unsigned>(snap.state),
             leftBuf,
             rightBuf,
             static_cast<unsigned>(confidence),
             static_cast<unsigned>(green),
             guidanceFresh ? "true" : "false",
             readyToStart ? "true" : "false",
             static_cast<unsigned>(kMinimumPathConfidence),
             static_cast<unsigned>(snap.completedPasses),
             sourceName(snap.source),
             snap.haltedByCommand ? "true" : "false",
             static_cast<unsigned>(snap.remoteDrive));
    return res;
  }

  HttpResult handlePath(uint32_t nowMs, const ClientAddr& clientIp, const char* clientHdr,
                        const char* body, size_t bodyLen) {
    if (!isValidClientHeader(clientHdr)) {
      return makeError(403, "missing_client_header");
    }
    if (!clientIp.valid) {
      return makeError(400, "unknown_client_addr");
    }
    if (!body || bodyLen == 0) {
      return makeError(400, "empty_body");
    }
    if (bodyLen > kMaxPathBodyBytes) {
      return makeError(413, "payload_too_large");
    }
    if (memchr(body, '\0', bodyLen) != nullptr) {
      return makeError(400, "invalid_nul_byte");
    }

    char line[kMaxPathBodyBytes + 1];
    memcpy(line, body, bodyLen);
    line[bodyLen] = '\0';

    size_t len = bodyLen;
    while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
      line[--len] = '\0';
    }
    if (len == 0) {
      return makeError(400, "empty_body");
    }
    if (strchr(line, '\n') != nullptr || strchr(line, '\r') != nullptr) {
      return makeError(400, "multiple_lines_not_allowed");
    }

    ggwire::Guidance candidate;
    if (!ggwire::parse(line, candidate)) {
      return makeError(400, "invalid_gg1_frame");
    }
    char canonical[64];
    if (!ggwire::encode(candidate, canonical, sizeof(canonical)) || strlen(canonical) != len + 1 ||
        memcmp(canonical, body, len) != 0) {
      return makeError(400, "invalid_gg1_frame");
    }

    LockGuard lock(mutex_);
    if (snapshot_.inMotion && snapshot_.source == kSourceUart) {
      return makeError(409, "uart_motion_active");
    }

    const bool priorFresh =
        hasAcceptedPath_ && isAgeWithin(nowMs, latestPathRxMs_, kGuidanceFreshMs);

    if (priorFresh) {
      if (!clientIp.equals(pathPublisherIp_)) {
        return makeError(409, "publisher_bound");
      }
      if (!ggwire::newerSequence(candidate.sequence, latestSeq_)) {
        return makeError(409, "stale_or_duplicate_sequence");
      }
    } else if (hasAcceptedPath_) {
      // Prior path exceeded freshness window: allow new epoch, but latch the break
      // so any active motion faults/stops before accepting the new stream.
      freshnessBreakLatched_ = true;
    }

    hasAcceptedPath_ = true;
    latestGuidance_ = candidate;
    latestPathRxMs_ = nowMs;
    latestSeq_ = candidate.sequence;
    pathPublisherIp_ = clientIp;
    pendingPathUpdate_ = true;

    HttpResult res;
    res.statusCode = 200;
    res.contentType = "application/json; charset=utf-8";
    snprintf(res.body, sizeof(res.body), "{\"accepted\":true,\"seq\":%u}",
             static_cast<unsigned>(candidate.sequence));
    return res;
  }

  HttpResult handleClaim(uint32_t nowMs, const ClientAddr& clientIp, const char* clientHdr,
                         bool remote = false) {
    if (!isValidClientHeader(clientHdr)) {
      return makeError(403, "missing_client_header");
    }
    if (!clientIp.valid) {
      return makeError(400, "unknown_client_addr");
    }

    LockGuard lock(mutex_);
    const bool active = leaseFreshLocked(nowMs);
    if (active && (!clientIp.equals(leaseOwnerIp_) || remoteLease_)) {
      return makeError(409, "lease_active");
    }
    if (remote && (!remoteAllowedLocked() || snapshot_.inMotion)) {
      return makeError(409, "rover_must_be_stopped");
    }
    if (active && !remote) {
      leaseUpdatedMs_ = nowMs;
    } else {
      generateSessionHex(leaseToken_, rngFn_);
      if (++leaseEpoch_ == 0) ++leaseEpoch_;
      pendingStartLease_ = 0;
      pendingMotorTest_ = MotorTest::None;
      leaseOwnerIp_ = clientIp;
      leaseUpdatedMs_ = nowMs;
      remoteLease_ = remote;
      remoteDrive_ = RemoteDrive::None;
    }

    HttpResult res;
    res.statusCode = 200;
    res.contentType = "application/json; charset=utf-8";
    snprintf(res.body, sizeof(res.body), "{\"session\":\"%s\",\"leaseMs\":%lu}",
             leaseToken_, static_cast<unsigned long>(remote ? kRemoteHoldMs : kOperatorLeaseMs));
    return res;
  }

  HttpResult handleHeartbeat(uint32_t nowMs, const ClientAddr& clientIp, const char* clientHdr,
                             const char* sessionHdr) {
    if (!isValidClientHeader(clientHdr)) {
      return makeError(403, "missing_client_header");
    }
    if (!clientIp.valid) {
      return makeError(400, "unknown_client_addr");
    }

    LockGuard lock(mutex_);
    if (remoteLease_ || !verifyLeaseLocked(nowMs, clientIp, sessionHdr)) {
      return makeError(403, "invalid_or_expired_session");
    }
    leaseUpdatedMs_ = nowMs;

    HttpResult res;
    res.statusCode = 200;
    res.contentType = "application/json; charset=utf-8";
    snprintf(res.body, sizeof(res.body), "{\"ok\":true,\"leaseMs\":%lu}",
             static_cast<unsigned long>(kOperatorLeaseMs));
    return res;
  }

  HttpResult handleStart(uint32_t nowMs, const ClientAddr& clientIp, const char* clientHdr,
                         const char* sessionHdr) {
    if (!isValidClientHeader(clientHdr)) {
      return makeError(403, "missing_client_header");
    }
    if (!clientIp.valid) {
      return makeError(400, "unknown_client_addr");
    }

    LockGuard lock(mutex_);
    if (remoteLease_ || !verifyLeaseLocked(nowMs, clientIp, sessionHdr)) {
      return makeError(403, "invalid_or_expired_session");
    }
    if (pendingStop_) {
      return makeError(409, "stop_pending");
    }
    if (snapshot_.inMotion || pendingMotorTest_ != MotorTest::None) {
      return makeError(409, "already_running");
    }
    if (snapshot_.state == kStateFault) {
      return makeError(409, "fault_latched");
    }
    if (snapshot_.state != kStateStopped && snapshot_.state != kStateRowComplete) {
      return makeError(409, "not_ready");
    }
    if (snapshot_.source != kSourceWifi) {
      return makeError(409, "wifi_guidance_required");
    }

    const bool guidanceFresh =
        snapshot_.guidanceSeen && isAgeWithin(nowMs, snapshot_.guidanceAtMs, kGuidanceFreshMs);
    const bool leftFresh =
        snapshot_.leftSampled && isAgeWithin(nowMs, snapshot_.leftAtMs, kSonarFreshMs);
    const bool rightFresh =
        snapshot_.rightSampled && isAgeWithin(nowMs, snapshot_.rightAtMs, kSonarFreshMs);
    if (!guidanceFresh || !leftFresh || !rightFresh ||
        snapshot_.confidence < kMinimumPathConfidence) {
      return makeError(409, "not_ready");
    }

    pendingStartLease_ = leaseEpoch_;

    HttpResult res;
    res.statusCode = 200;
    res.contentType = "application/json; charset=utf-8";
    snprintf(res.body, sizeof(res.body), "{\"queued\":true}");
    return res;
  }

  HttpResult handleStop(const char* clientHdr) {
    if (!isValidClientHeader(clientHdr)) {
      return makeError(403, "missing_client_header");
    }

    LockGuard lock(mutex_);
    pendingStop_ = true;
    pendingStartLease_ = 0;
    pendingMotorTest_ = MotorTest::None;
    cancelRemoteLocked();

    HttpResult res;
    res.statusCode = 200;
    res.contentType = "application/json; charset=utf-8";
    snprintf(res.body, sizeof(res.body), "{\"stopped\":true}");
    return res;
  }

  HttpResult handleMotorTest(uint32_t now, const ClientAddr& clientIp, const char* clientHdr,
                              const char* session, MotorTest test) {
    if (!isValidClientHeader(clientHdr)) return makeError(403, "missing_client_header");
    LockGuard lock(mutex_);
    if (remoteLease_ || !verifyLeaseLocked(now, clientIp, session)) return makeError(403, "invalid_or_expired_session");
    if (test == MotorTest::None) return makeError(400, "invalid_motor_test");
    if (snapshot_.state != kStateStopped || snapshot_.inMotion || pendingStop_ || pendingStartLease_ != 0 ||
        pendingMotorTest_ != MotorTest::None) return makeError(409, "rover_must_be_stopped");
    pendingMotorTest_ = test;
    HttpResult res;
    strcpy(res.body, "{\"queued\":true}");
    return res;
  }

  HttpResult handleRemoteDrive(uint32_t now, const ClientAddr& clientIp, const char* clientHdr,
                               const char* session, RemoteDrive direction, bool hold, bool stop) {
    if (!isValidClientHeader(clientHdr)) return makeError(403, "missing_client_header");
    LockGuard lock(mutex_);
    if (!remoteLease_ || !verifyLeaseLocked(now, clientIp, session)) {
      return makeError(403, "invalid_or_expired_session");
    }
    if (stop) {
      cancelRemoteLocked();
      HttpResult res;
      strcpy(res.body, "{\"stopped\":true}");
      return res;
    }
    if (!hold && direction == RemoteDrive::None) return makeError(400, "invalid_direction");
    if (!remoteAllowedLocked() || hold != (remoteDrive_ != RemoteDrive::None)) {
      return makeError(409, "remote_press_state_conflict");
    }
    if (!hold) {
      if (snapshot_.inMotion) return makeError(409, "rover_must_be_stopped");
      remoteDrive_ = direction;
    }
    leaseUpdatedMs_ = now;
    HttpResult res;
    strcpy(res.body, "{\"accepted\":true}");
    return res;
  }

 private:
#if ROVER_WIFI_ESP32
  struct Mutex {
    mutable portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
  };
  struct LockGuard {
    explicit LockGuard(const Mutex& m) : m_(m) { portENTER_CRITICAL(&m_.mux); }
    ~LockGuard() { portEXIT_CRITICAL(&m_.mux); }
    const Mutex& m_;
  };
#else
  struct Mutex {
    mutable std::mutex mtx;
  };
  struct LockGuard {
    explicit LockGuard(const Mutex& m) : lock_(m.mtx) {}
    std::unique_lock<std::mutex> lock_;
  };
#endif

  static HttpResult makeError(uint16_t code, const char* reason) {
    HttpResult res;
    res.statusCode = code;
    res.contentType = "application/json; charset=utf-8";
    snprintf(res.body, sizeof(res.body), "{\"error\":\"%s\"}", reason ? reason : "error");
    return res;
  }

  bool verifyLeaseLocked(uint32_t nowMs, const ClientAddr& clientIp,
                         const char* sessionHdr) const {
    if (!leaseFreshLocked(nowMs)) {
      return false;
    }
    if (!clientIp.equals(leaseOwnerIp_)) {
      return false;
    }
    if (!sessionHdr || strlen(sessionHdr) != kSessionTokenHexLen) {
      return false;
    }
    return constantTimeEquals(sessionHdr, leaseToken_, kSessionTokenHexLen);
  }

  bool leaseFreshLocked(uint32_t now) const {
    return leaseOwnerIp_.valid &&
           isAgeWithin(now, leaseUpdatedMs_, remoteLease_ ? kRemoteHoldMs : kOperatorLeaseMs);
  }

  bool remoteAllowedLocked() const {
    return (snapshot_.state == kStateStopped || snapshot_.state == kStateRowComplete) &&
           !pendingStop_ && pendingStartLease_ == 0 && pendingMotorTest_ == MotorTest::None;
  }

  void cancelRemoteLocked() {
    if (!remoteLease_) return;
    leaseOwnerIp_ = {};
    remoteLease_ = false;
    remoteDrive_ = RemoteDrive::None;
  }

  Mutex mutex_;
  RandomBytesFn rngFn_ = nullptr;

  StatusSnapshot snapshot_;

  bool hasAcceptedPath_ = false;
  bool pendingPathUpdate_ = false;
  bool freshnessBreakLatched_ = false;
  ggwire::Guidance latestGuidance_;
  uint32_t latestPathRxMs_ = 0;
  uint16_t latestSeq_ = 0;
  ClientAddr pathPublisherIp_;

  uint32_t leaseEpoch_ = 0;
  uint32_t leaseUpdatedMs_ = 0;
  ClientAddr leaseOwnerIp_;
  char leaseToken_[kSessionTokenHexLen + 1] = {};
  bool remoteLease_ = false;
  RemoteDrive remoteDrive_ = RemoteDrive::None;

  bool pendingStop_ = false;
  uint32_t pendingStartLease_ = 0;
  MotorTest pendingMotorTest_ = MotorTest::None;
};

#if ROVER_WIFI_ESP32

namespace detail {

static constexpr char kSoftApSsid[] = "GreenGuard-Rover";
static constexpr char kPrefsNamespace[] = "gg_wifi";
static constexpr char kPrefsPassKey[] = "ap_pass";
static constexpr size_t kGeneratedPasswordLen = 12;

inline void generateRandomPassword(char out[kGeneratedPasswordLen + 1]) {
  static constexpr char kAlphabet[] =
      "ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz23456789";
  static constexpr uint32_t kAlphabetLen = sizeof(kAlphabet) - 1;
  static constexpr uint32_t kLimit = UINT32_MAX - (UINT32_MAX % kAlphabetLen);
  for (size_t i = 0; i < kGeneratedPasswordLen; ++i) {
    uint32_t r = 0;
    do {
      r = esp_random();
    } while (r >= kLimit);
    out[i] = kAlphabet[r % kAlphabetLen];
  }
  out[kGeneratedPasswordLen] = '\0';
}

inline void loadOrCreateApPassword(char out[64]) {
  Preferences prefs;
  bool prefsOk = prefs.begin(kPrefsNamespace, false);
  if (prefsOk) {
    const String existing = prefs.getString(kPrefsPassKey, "");
    if (existing.length() >= 8 && existing.length() <= 63) {
      snprintf(out, 64, "%s", existing.c_str());
      prefs.end();
      return;
    }
  }
  char generated[kGeneratedPasswordLen + 1];
  generateRandomPassword(generated);
  snprintf(out, 64, "%s", generated);
  if (prefsOk) {
    prefs.putString(kPrefsPassKey, out);
    prefs.end();
  }
}

inline ClientAddr extractClientAddr(httpd_req_t* req) {
  ClientAddr result;
  const int sockfd = httpd_req_to_sockfd(req);
  if (sockfd < 0) return result;
  struct sockaddr_storage storage = {};
  socklen_t len = sizeof(storage);
  if (getpeername(sockfd, reinterpret_cast<struct sockaddr*>(&storage), &len) != 0) {
    return result;
  }
  if (storage.ss_family == AF_INET) {
    const struct sockaddr_in* s4 = reinterpret_cast<const struct sockaddr_in*>(&storage);
    result.len = 4;
    result.valid = true;
    memcpy(result.bytes, &s4->sin_addr.s_addr, 4);
  } else if (storage.ss_family == AF_INET6) {
    const struct sockaddr_in6* s6 = reinterpret_cast<const struct sockaddr_in6*>(&storage);
    const uint8_t* raw = s6->sin6_addr.s6_addr;
    bool v4Mapped = true;
    for (int i = 0; i < 10; ++i) {
      if (raw[i] != 0) {
        v4Mapped = false;
        break;
      }
    }
    if (v4Mapped && raw[10] == 0xFF && raw[11] == 0xFF) {
      result.len = 4;
      result.valid = true;
      memcpy(result.bytes, raw + 12, 4);
    } else {
      result.len = 16;
      result.valid = true;
      memcpy(result.bytes, raw, 16);
    }
  }
  return result;
}

inline bool readHeaderBounded(httpd_req_t* req, const char* name, char* out, size_t capacity) {
  if (!out || capacity == 0) return false;
  out[0] = '\0';
  const size_t len = httpd_req_get_hdr_value_len(req, name);
  if (len == 0 || len >= capacity) return false;
  return httpd_req_get_hdr_value_str(req, name, out, capacity) == ESP_OK;
}

inline const char* statusString(uint16_t code) {
  switch (code) {
    case 200:
      return "200 OK";
    case 400:
      return "400 Bad Request";
    case 403:
      return "403 Forbidden";
    case 409:
      return "409 Conflict";
    case 413:
      return "413 Payload Too Large";
    default:
      return "500 Internal Server Error";
  }
}

inline esp_err_t sendHttpResult(httpd_req_t* req, const HttpResult& res) {
  httpd_resp_set_status(req, statusString(res.statusCode));
  httpd_resp_set_type(req, res.contentType);
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  return httpd_resp_send(req, res.body, HTTPD_RESP_USE_STRLEN);
}

inline int drainSmallBody(httpd_req_t* req, size_t maxBytes) {
  if (req->content_len == 0) return 0;
  if (req->content_len > maxBytes) return 413;
  char scratch[64];
  size_t remaining = req->content_len;
  int timeoutRetries = 0;
  while (remaining > 0) {
    const size_t chunk = remaining > sizeof(scratch) ? sizeof(scratch) : remaining;
    const int r = httpd_req_recv(req, scratch, chunk);
    if (r == HTTPD_SOCK_ERR_TIMEOUT) {
      if (++timeoutRetries > 3) return -1;
      continue;
    }
    if (r <= 0) return -1;
    remaining -= static_cast<size_t>(r);
  }
  return 0;
}

inline bool prepareSmallPost(httpd_req_t* req, char* clientHdr, size_t clientCap,
                             esp_err_t& outErr) {
  const int drainStatus = drainSmallBody(req, 256);
  if (drainStatus < 0) {
    outErr = ESP_FAIL;
    return false;
  }
  if (drainStatus == 413) {
    HttpResult tooBig;
    tooBig.statusCode = 413;
    snprintf(tooBig.body, sizeof(tooBig.body), "{\"error\":\"payload_too_large\"}");
    outErr = sendHttpResult(req, tooBig);
    return false;
  }
  readHeaderBounded(req, "X-GreenGuard-Client", clientHdr, clientCap);
  return true;
}

inline WifiBridge* bridgeFromReq(httpd_req_t* req) {
  return static_cast<WifiBridge*>(req->user_ctx);
}

inline esp_err_t onGetRoot(httpd_req_t* req) {
  return sendHttpResult(req, bridgeFromReq(req)->handleInfo(true));
}

inline esp_err_t onGetInfo(httpd_req_t* req) {
  return sendHttpResult(req, bridgeFromReq(req)->handleInfo(false));
}

inline esp_err_t onGetStatus(httpd_req_t* req) {
  return sendHttpResult(req, bridgeFromReq(req)->handleStatus(millis()));
}

inline esp_err_t onPostPath(httpd_req_t* req) {
  WifiBridge* bridge = bridgeFromReq(req);
  char clientHdr[16];
  readHeaderBounded(req, "X-GreenGuard-Client", clientHdr, sizeof(clientHdr));
  if (!isValidClientHeader(clientHdr)) {
    return sendHttpResult(req, bridge->handlePath(millis(), extractClientAddr(req), clientHdr, "", 0));
  }

  if (req->content_len == 0) {
    return sendHttpResult(req, bridge->handlePath(millis(), extractClientAddr(req), clientHdr, "", 0));
  }
  if (req->content_len > kMaxPathBodyBytes) {
    HttpResult tooBig;
    tooBig.statusCode = 413;
    snprintf(tooBig.body, sizeof(tooBig.body), "{\"error\":\"payload_too_large\"}");
    return sendHttpResult(req, tooBig);
  }

  char buf[kMaxPathBodyBytes + 1];
  size_t received = 0;
  int timeoutRetries = 0;
  while (received < req->content_len) {
    const int r = httpd_req_recv(req, buf + received, req->content_len - received);
    if (r == HTTPD_SOCK_ERR_TIMEOUT) {
      if (++timeoutRetries > 3) return ESP_FAIL;
      continue;
    }
    if (r <= 0) return ESP_FAIL;
    received += static_cast<size_t>(r);
  }
  buf[received] = '\0';

  const uint32_t rxMs = millis();
  return sendHttpResult(
      req, bridge->handlePath(rxMs, extractClientAddr(req), clientHdr, buf, received));
}

inline esp_err_t onPostClaim(httpd_req_t* req) {
  char clientHdr[16];
  esp_err_t err = ESP_OK;
  if (!prepareSmallPost(req, clientHdr, sizeof(clientHdr), err)) return err;
  char query[8] = {};
  const bool remote = httpd_req_get_url_query_str(req, query, sizeof(query)) == ESP_OK &&
                      strcmp(query, "remote") == 0;
  return sendHttpResult(
      req, bridgeFromReq(req)->handleClaim(millis(), extractClientAddr(req), clientHdr, remote));
}

inline esp_err_t onPostHeartbeat(httpd_req_t* req) {
  char clientHdr[16];
  esp_err_t err = ESP_OK;
  if (!prepareSmallPost(req, clientHdr, sizeof(clientHdr), err)) return err;
  char sessionHdr[kSessionTokenHexLen + 8];
  readHeaderBounded(req, "X-GreenGuard-Session", sessionHdr, sizeof(sessionHdr));
  return sendHttpResult(
      req, bridgeFromReq(req)->handleHeartbeat(millis(), extractClientAddr(req),
                                               clientHdr, sessionHdr));
}

inline esp_err_t onPostStart(httpd_req_t* req) {
  char clientHdr[16];
  esp_err_t err = ESP_OK;
  if (!prepareSmallPost(req, clientHdr, sizeof(clientHdr), err)) return err;
  char sessionHdr[kSessionTokenHexLen + 8];
  readHeaderBounded(req, "X-GreenGuard-Session", sessionHdr, sizeof(sessionHdr));
  return sendHttpResult(
      req, bridgeFromReq(req)->handleStart(millis(), extractClientAddr(req),
                                           clientHdr, sessionHdr));
}

inline esp_err_t onPostStop(httpd_req_t* req) {
  char clientHdr[16];
  esp_err_t err = ESP_OK;
  if (!prepareSmallPost(req, clientHdr, sizeof(clientHdr), err)) return err;
  return sendHttpResult(req, bridgeFromReq(req)->handleStop(clientHdr));
}

inline esp_err_t onGetRemote(httpd_req_t* req) {
  static const char page[] = R"HTML(<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>GreenGuard Remote</title>
<style>
*{box-sizing:border-box}body{margin:0;padding:1.3rem;background:#f1f5ee;color:#172a1e;font:17px system-ui}
main{max-width:23rem;margin:auto}h1{font-size:1.85rem;margin-bottom:.4rem}p{line-height:1.45}
.pad{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:.55rem;margin-top:1.4rem}
button{min-height:4rem;padding:.4rem .15rem;font:600 .92rem system-ui;border:1px solid #286447;
border-radius:.65rem;background:#fff;color:#143923;touch-action:none;user-select:none;-webkit-touch-callout:none}
button[data-drive="f"],button[data-drive="b"]{grid-column:2}button[data-drive="l"]{grid-column:1}
.pressed{background:#215b3d;color:white}#stop{background:#a02722;color:#fff;border-color:#a02722}
</style>
<main>
<h1>GreenGuard Remote</h1><p>Hold a direction to drive at 100%. Release it to stop.</p>
<div class="pad" aria-label="Drive controls">
  <button data-drive="f">Forward</button>
  <button data-drive="l">Left</button><button id="stop">Stop</button><button data-drive="r">Right</button>
  <button data-drive="b">Reverse</button>
</div>
<p id="status" role="status">Stopped. Hold a direction to drive.</p>
</main>
<script>
const status = document.getElementById('status');
let active = null;
let running = false;

async function post(path, session = '') {
  const headers = {'X-GreenGuard-Client': '1'};
  if (session) headers['X-GreenGuard-Session'] = session;
  const abort = new AbortController();
  const timeout = setTimeout(() => abort.abort(), 650);
  try {
    const response = await fetch(path, {method: 'POST', headers, signal: abort.signal, cache: 'no-store'});
    if (!response.ok) throw new Error('The rover rejected the command.');
    return await response.json();
  } finally {
    clearTimeout(timeout);
  }
}

async function stop(session = '') {
  try {
    await post(session ? '/api/remote?stop' : '/api/stop', session);
    status.textContent = 'Stopped.';
  } catch (_) {
    status.textContent = 'Connection lost. The rover stops when drive commands expire.';
  }
}

function release() {
  if (!active) return;
  const press = active;
  active = null;
  press.button.classList.remove('pressed');
  status.textContent = 'Stopping…';
  if (press.session) press.stop = stop(press.session);
}

async function press(button, input) {
  if (running || document.hidden) return;
  const current = {button, input};
  active = current;
  running = true;
  button.classList.add('pressed');
  status.textContent = 'Connecting…';
  try {
    const {session} = await post('/api/main/claim?remote');
    current.session = session;
    if (active !== current) {
      await stop(session);
      return;
    }
    await post('/api/remote?' + button.dataset.drive, session);
    if (active === current) status.textContent = button.textContent + ' · 100%';
    while (active === current) {
      await new Promise(resolve => setTimeout(resolve, 100));
      if (active === current) await post('/api/remote?hold', session);
    }
  } catch (_) {
    if (active === current) {
      release();
      if (current.stop) await current.stop;
      else status.textContent = 'Could not take control. Check Wi-Fi and that the rover is stopped.';
    }
  } finally {
    if (current.stop) await current.stop;
    running = false;
  }
}

for (const button of document.querySelectorAll('[data-drive]')) {
  button.addEventListener('pointerdown', event => {
    if (event.button !== 0 || running) return;
    event.preventDefault();
    button.setPointerCapture(event.pointerId);
    press(button, event.pointerId);
  });
  for (const type of ['pointerup', 'pointercancel', 'lostpointercapture']) {
    button.addEventListener(type, event => {
      if (active?.button === button && active.input === event.pointerId) release();
    });
  }
  button.addEventListener('keydown', event => {
    if (event.key !== ' ' && event.key !== 'Enter') return;
    event.preventDefault();
    if (!event.repeat) press(button, event.key);
  });
  button.addEventListener('keyup', event => {
    if (active?.button === button && active.input === event.key) release();
  });
  button.addEventListener('blur', () => { if (active?.button === button) release(); });
  button.addEventListener('contextmenu', event => event.preventDefault());
}
document.getElementById('stop').addEventListener('click', () => active ? release() : stop());
document.addEventListener('visibilitychange', () => { if (document.hidden) release(); });
window.addEventListener('blur', release);
window.addEventListener('pagehide', release);
</script></html>)HTML";
  httpd_resp_set_type(req, "text/html; charset=utf-8");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  return httpd_resp_send(req, page, HTTPD_RESP_USE_STRLEN);
}

inline esp_err_t onPostRemote(httpd_req_t* req) {
  char clientHdr[16];
  esp_err_t err = ESP_OK;
  if (!prepareSmallPost(req, clientHdr, sizeof(clientHdr), err)) return err;
  char sessionHdr[kSessionTokenHexLen + 8];
  readHeaderBounded(req, "X-GreenGuard-Session", sessionHdr, sizeof(sessionHdr));
  char query[8] = {};
  RemoteDrive direction = RemoteDrive::None;
  bool hold = false;
  bool stop = false;
  if (httpd_req_get_url_query_str(req, query, sizeof(query)) == ESP_OK) {
    if (strcmp(query, "f") == 0) direction = RemoteDrive::Forward;
    if (strcmp(query, "b") == 0) direction = RemoteDrive::Reverse;
    if (strcmp(query, "l") == 0) direction = RemoteDrive::Left;
    if (strcmp(query, "r") == 0) direction = RemoteDrive::Right;
    hold = strcmp(query, "hold") == 0;
    stop = strcmp(query, "stop") == 0;
  }
  return sendHttpResult(req, bridgeFromReq(req)->handleRemoteDrive(
      millis(), extractClientAddr(req), clientHdr, sessionHdr, direction, hold, stop));
}

inline esp_err_t onGetMotorTest(httpd_req_t* req) {
  static const char page[] = R"HTML(<!doctype html><html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1"><title>GreenGuard Motor Test</title>
<style>body{font:16px system-ui;background:#f4f8f2;color:#153423;margin:1.3rem auto;padding:0 1rem;max-width:28rem}button{font:inherit;margin:.3rem .15rem;padding:.7rem;min-height:44px}#stop{color:white;background:#9b2d24;border:0;border-radius:.35rem}label{display:block;margin:1rem 0}</style>
<h1>Motor test</h1><p>Raise all four wheels. Each button runs one side at 30% for less than half a second.</p>
<label><input id="armed" type="checkbox"> All wheels are clear.</label>
<div><button data-test="lf" disabled>Left forward</button><button data-test="lr" disabled>Left reverse</button></div>
<div><button data-test="rf" disabled>Right forward</button><button data-test="rr" disabled>Right reverse</button></div>
<p><button id="stop">Stop</button></p><p id="status" role="status">Waiting for a test.</p>
<script>
const armed=document.getElementById('armed'), status=document.getElementById('status');
const buttons=[...document.querySelectorAll('[data-test]')];
let busy=false, attempt=0;
function refresh(){buttons.forEach(button=>button.disabled=!armed.checked||busy)}
async function post(path,session){const headers={'X-GreenGuard-Client':'1'};if(session)headers['X-GreenGuard-Session']=session;
  const result=await fetch(path,{method:'POST',headers});const json=await result.json();
  if(!result.ok)throw Error(json.error==='lease_active'?'Disconnect the main-phone rover controls and try again.':json.error.replaceAll('_',' '));return json;}
armed.onchange=refresh;
buttons.forEach(button=>button.onclick=async()=>{if(busy||!armed.checked)return;busy=true;const current=++attempt;refresh();
  try{const {session}=await post('/api/main/claim');if(current!==attempt||!armed.checked)return;
    await post('/api/motor-test?'+button.dataset.test,session);
    if(current===attempt)status.textContent=button.textContent+' pulse queued.';
  }catch(error){if(current===attempt)status.textContent=error.message;}
  finally{setTimeout(()=>{busy=false;refresh();},550);}});
document.getElementById('stop').onclick=async()=>{++attempt;armed.checked=false;refresh();
  try{await post('/api/stop');status.textContent='Stop sent.';}catch(error){status.textContent=error.message;}};
</script></html>)HTML";
  httpd_resp_set_type(req, "text/html; charset=utf-8");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  return httpd_resp_send(req, page, HTTPD_RESP_USE_STRLEN);
}

inline esp_err_t onPostMotorTest(httpd_req_t* req) {
  char clientHdr[16];
  esp_err_t err = ESP_OK;
  if (!prepareSmallPost(req, clientHdr, sizeof(clientHdr), err)) return err;
  char sessionHdr[kSessionTokenHexLen + 8];
  readHeaderBounded(req, "X-GreenGuard-Session", sessionHdr, sizeof(sessionHdr));
  char query[8] = {};
  MotorTest test = MotorTest::None;
  if (httpd_req_get_url_query_str(req, query, sizeof(query)) == ESP_OK) {
    if (strcmp(query, "lf") == 0) test = MotorTest::LeftForward;
    if (strcmp(query, "lr") == 0) test = MotorTest::LeftReverse;
    if (strcmp(query, "rf") == 0) test = MotorTest::RightForward;
    if (strcmp(query, "rr") == 0) test = MotorTest::RightReverse;
  }
  return sendHttpResult(req, bridgeFromReq(req)->handleMotorTest(millis(), extractClientAddr(req),
                                                                  clientHdr, sessionHdr, test));
}

}  // namespace detail

inline bool beginWifiAndHttp(WifiBridge& bridge) {
  char apPassword[64] = {};
  detail::loadOrCreateApPassword(apPassword);

  WiFi.mode(WIFI_AP);
  const IPAddress apIp(192, 168, 4, 1);
  const IPAddress netMask(255, 255, 255, 0);
  WiFi.softAPConfig(apIp, apIp, netMask);
  const bool apStarted = WiFi.softAP(detail::kSoftApSsid, apPassword, 1, 0, 2);
  if (!apStarted) {
    Serial.println("WiFi SoftAP start failed");
    return false;
  }

  Serial.printf("WiFi SoftAP SSID: %s  Password: %s  IP: %s\n",
                detail::kSoftApSsid, apPassword, WiFi.softAPIP().toString().c_str());

  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.stack_size = 6144;
  config.max_uri_handlers = 12;
  config.max_open_sockets = 5;
  config.lru_purge_enable = true;

  static httpd_handle_t server = nullptr;
  if (httpd_start(&server, &config) != ESP_OK) {
    Serial.println("HTTP server start failed");
    return false;
  }

  const httpd_uri_t routes[] = {
      {"/", HTTP_GET, detail::onGetRoot, &bridge},
      {"/api/info", HTTP_GET, detail::onGetInfo, &bridge},
      {"/api/status", HTTP_GET, detail::onGetStatus, &bridge},
      {"/api/path", HTTP_POST, detail::onPostPath, &bridge},
      {"/api/main/claim", HTTP_POST, detail::onPostClaim, &bridge},
      {"/api/main/heartbeat", HTTP_POST, detail::onPostHeartbeat, &bridge},
      {"/api/start", HTTP_POST, detail::onPostStart, &bridge},
      {"/api/stop", HTTP_POST, detail::onPostStop, &bridge},
      {"/remote", HTTP_GET, detail::onGetRemote, &bridge},
      {"/api/remote", HTTP_POST, detail::onPostRemote, &bridge},
      {"/motor-test", HTTP_GET, detail::onGetMotorTest, &bridge},
      {"/api/motor-test", HTTP_POST, detail::onPostMotorTest, &bridge},
  };
  for (size_t i = 0; i < sizeof(routes) / sizeof(routes[0]); ++i) {
    if (httpd_register_uri_handler(server, &routes[i]) != ESP_OK) {
      Serial.printf("HTTP route registration failed for %s\n", routes[i].uri);
      return false;
    }
  }

  Serial.println("HTTP bridge ready on http://192.168.4.1/");
  return true;
}

#endif  // ROVER_WIFI_ESP32

}  // namespace ggwifi
