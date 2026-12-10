// GreenGuard main controller for classic ESP32 NodeMCU (ESP32-WROOM-32).
// Hardware profile: SmartElex 10D; 4x JGB37-520 motors; Waveshare ESP32-S3-CAM-OV5640;
// two HC-SR04s; SmartElex NEO-M9N GPS; phone connects over BLE.
// MPU6050 and plant counting are deliberately not included in this revision.

#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <freertos/FreeRTOS.h>
#include "guidance_wire.h"
#include "rover_wifi.h"

namespace pins {
constexpr uint8_t motorLeftPwm = 25;
constexpr uint8_t motorLeftDir = 26;
constexpr uint8_t motorRightPwm = 27;
constexpr uint8_t motorRightDir = 14;
constexpr uint8_t sonarLeftTrig = 32;
constexpr uint8_t sonarLeftEcho = 33;
constexpr uint8_t sonarRightTrig = 18;
constexpr uint8_t sonarRightEcho = 19;
constexpr uint8_t cameraRx = 21; // from Waveshare GPIO43 / TX
constexpr uint8_t cameraTx = 22; // to Waveshare GPIO44 / RX
constexpr uint8_t gpsRx = 16;    // from GPS TX
constexpr uint8_t gpsTx = 17;    // to GPS RX
}

static constexpr uint32_t kMotorPwmHz = 400;  // 10D manual permits up to 490 Hz.
static constexpr uint8_t kMotorPwmBits = 8;
static constexpr uint16_t kCruisePermille = 270;
static constexpr uint16_t kGapCrawlPermille = 230;
static constexpr uint16_t kMinimumPathConfidence = ggwifi::kMinimumPathConfidence;
static constexpr uint16_t kPlantVisiblePermille = 70;
static constexpr uint32_t kGuidanceFreshMs = 350;
static constexpr uint32_t kSonarFreshMs = 500;
static constexpr uint32_t kGpsFreshMs = 5000;
static constexpr uint32_t kSonarTriggerPeriodMs = 75;
static constexpr uint32_t kSonarTimeoutUs = 25000;
static constexpr uint32_t kTurnaroundPauseMs = 300;
static constexpr float kRequiredBlankGapMeters = 1.5f;
static constexpr float kNominalFullSpeedMps = 0.336f; // 107 RPM, 60 mm wheel, no-load estimate.
static constexpr uint32_t kStatusPeriodMs = 500;
static constexpr uint8_t kCommandStart = 1;
static constexpr uint8_t kCommandStop = 2;
static constexpr uint8_t kStatusReadyToStart = 1 << 3;

static const char* kServiceUuid = "6e400001-b5a3-f393-e0a9-e50e24dcca9e";
static const char* kCommandUuid = "6e400002-b5a3-f393-e0a9-e50e24dcca9e";
static const char* kStatusUuid = "6e400003-b5a3-f393-e0a9-e50e24dcca9e";

enum class RoverState : uint8_t {
  STOPPED = 0,
  PASS_OUT = 1,
  GAP_OUT = 2,
  PASS_RETURN = 3,
  GAP_RETURN = 4,
  ROW_COMPLETE = 5,
  FAULT = 6,
};

// Control-loop-only enums; HTTP handlers never read or mutate these directly.
enum class GuidanceSource : uint8_t {
  NONE = ggwifi::kSourceNone,
  UART = ggwifi::kSourceUart,
  WIFI = ggwifi::kSourceWifi,
};

enum class RunOwner : uint8_t {
  NONE = 0,
  BLE = 1,
  WIFI = 2,
};

struct RangeSample {
  float cm = -1.0f;
  uint32_t atMs = 0;
  bool sampled = false;
  bool echo = false;
};

static HardwareSerial cameraLink(1);
static HardwareSerial gpsLink(2);
static BLECharacteristic* statusCharacteristic = nullptr;
static BLEServer* bleServer = nullptr;
static volatile bool phoneConnected = false;
static portMUX_TYPE commandMux = portMUX_INITIALIZER_UNLOCKED;
static uint8_t pendingCommand = 0;
static volatile bool pendingBleDisconnect = false;
static ggwifi::WifiBridge wifiBridge;
static GuidanceSource guidanceSource = GuidanceSource::NONE;
static RunOwner runOwner = RunOwner::NONE;
static uint32_t runWifiLease = 0;
static uint32_t motorTestLease = 0;
static uint32_t motorTestEndsAt = 0;
static ggwifi::RemoteDrive appliedRemoteDrive = ggwifi::RemoteDrive::None;
static RangeSample rangeLeft;
static RangeSample rangeRight;
static RoverState state = RoverState::STOPPED;
static ggwire::Guidance guidance;
static bool guidanceSeen = false;
static bool sequenceSeen = false;
static bool gpsFix = false;
static double gpsLatitude = 0.0;
static double gpsLongitude = 0.0;
static uint32_t gpsFixAtMs = 0;
static uint32_t guidanceAtMs = 0;
static uint32_t lastStatusAtMs = 0;
static uint32_t lastSonarAtMs = 0;
static uint32_t gapLastIntegrateMs = 0;
static uint32_t turnaroundPauseUntilMs = 0;
static float gapEstimateMeters = 0.0f;
static uint8_t completedPasses = 0;
static uint8_t sonarTurn = 0;
static bool haltedByCommand = false;
static bool turnaroundPausePending = false;
static char cameraLine[80];
static size_t cameraLineLength = 0;
static char gpsLine[128];
static size_t gpsLineLength = 0;
static const uint8_t kSonarByteNoEcho = 255;

static void allMotorsStop() {
  ledcWrite(pins::motorLeftPwm, 0);
  ledcWrite(pins::motorRightPwm, 0);
}

static void setMotor(uint8_t pwmPin, uint8_t dirPin, bool forward, uint16_t speedPermille) {
  if (speedPermille == 0) {
    ledcWrite(pwmPin, 0);
    return;
  }
  digitalWrite(dirPin, forward ? HIGH : LOW);
  // In independent PWM mode, 8-94% input maps to 8-100% motor speed.
  // Convert the requested motor-speed percentage back to the driver's input range.
  float motorSpeedPercent = static_cast<float>(speedPermille) / 10.0f;
  if (motorSpeedPercent < 8.0f) motorSpeedPercent = 8.0f;
  if (motorSpeedPercent > 100.0f) motorSpeedPercent = 100.0f;
  float inputPercent = 8.0f + ((motorSpeedPercent - 8.0f) * 86.0f / 92.0f);
  if (inputPercent > 94.0f) inputPercent = 94.0f;
  const uint8_t duty = static_cast<uint8_t>((inputPercent * 255.0f / 100.0f) + 0.5f);
  ledcWrite(pwmPin, duty);
}

static void drive(uint16_t leftSpeed, uint16_t rightSpeed, bool forward) {
  setMotor(pins::motorLeftPwm, pins::motorLeftDir, forward, leftSpeed);
  setMotor(pins::motorRightPwm, pins::motorRightDir, forward, rightSpeed);
}

static bool isMotionActive(RoverState s) {
  return s == RoverState::PASS_OUT || s == RoverState::GAP_OUT ||
         s == RoverState::PASS_RETURN || s == RoverState::GAP_RETURN;
}

static void latchFault() {
  allMotorsStop();
  motorTestLease = 0;
  turnaroundPausePending = false;
  runOwner = RunOwner::NONE;
  state = RoverState::FAULT;
}

static void setStopped() {
  allMotorsStop();
  motorTestLease = 0;
  wifiBridge.cancelRemoteDrive();
  appliedRemoteDrive = ggwifi::RemoteDrive::None;
  // A normal Stop or BLE disconnect must never clear a latched safety fault.
  if (state != RoverState::FAULT) {
    state = RoverState::STOPPED;
    gapEstimateMeters = 0.0f;
  }
  turnaroundPausePending = false;
  runOwner = RunOwner::NONE;
  haltedByCommand = true;
}

static bool parseNmeaCoord(const char* value, const char* hemisphere, double& degrees) {
  if (!value || !hemisphere || !*value || !*hemisphere) return false;
  const double raw = atof(value);
  const int whole = static_cast<int>(raw / 100.0);
  double converted = whole + (raw - whole * 100.0) / 60.0;
  if (hemisphere[0] == 'S' || hemisphere[0] == 'W') converted = -converted;
  degrees = converted;
  return true;
}

static bool nmeaChecksumOk(const char* line) {
  if (!line || line[0] != '$') return false;
  const char* star = strchr(line, '*');
  if (!star || strlen(star + 1) < 2) return false;
  uint8_t checksum = 0;
  for (const char* p = line + 1; p < star; ++p) checksum ^= static_cast<uint8_t>(*p);
  char* end = nullptr;
  const unsigned long expected = strtoul(star + 1, &end, 16);
  return end != star + 1 && checksum == static_cast<uint8_t>(expected);
}

static void handleNmeaLine(char* line) {
  if (!nmeaChecksumOk(line)) return;
  char* star = strchr(line, '*');
  if (star) *star = '\0';
  char* fields[16] = {};
  size_t count = 0;
  char* save = nullptr;
  for (char* token = strtok_r(line, ",", &save); token && count < 16;
       token = strtok_r(nullptr, ",", &save)) fields[count++] = token;
  if (!count || !fields[0]) return;
  if (strlen(fields[0]) < 3) return;
  const char* type = fields[0] + strlen(fields[0]) - 3;
  double lat = 0.0, lon = 0.0;
  if (strcmp(type, "RMC") == 0 && count > 6) {
    gpsFix = strcmp(fields[2], "A") == 0 && parseNmeaCoord(fields[3], fields[4], lat) &&
             parseNmeaCoord(fields[5], fields[6], lon);
  } else if (strcmp(type, "GGA") == 0 && count > 6) {
    gpsFix = atoi(fields[6]) > 0 && parseNmeaCoord(fields[2], fields[3], lat) &&
             parseNmeaCoord(fields[4], fields[5], lon);
  } else {
    return;
  }
  if (gpsFix) {
    gpsLatitude = lat;
    gpsLongitude = lon;
    gpsFixAtMs = millis();
  }
}

static void pollGps() {
  while (gpsLink.available()) {
    const char c = static_cast<char>(gpsLink.read());
    if (c == '\n') {
      gpsLine[gpsLineLength] = '\0';
      handleNmeaLine(gpsLine);
      gpsLineLength = 0;
    } else if (c != '\r' && gpsLineLength < sizeof(gpsLine) - 1) {
      gpsLine[gpsLineLength++] = c;
    } else if (gpsLineLength >= sizeof(gpsLine) - 1) {
      gpsLineLength = 0;
    }
  }
}

static void pollCamera() {
  while (cameraLink.available()) {
    const char c = static_cast<char>(cameraLink.read());
    if (c == '\n') {
      cameraLine[cameraLineLength] = '\0';
      ggwire::Guidance candidate;
      if (ggwire::parse(cameraLine, candidate) &&
          guidanceSource != GuidanceSource::WIFI &&
          (!sequenceSeen || ggwire::newerSequence(candidate.sequence, guidance.sequence))) {
        guidance = candidate;
        sequenceSeen = true;
        guidanceSeen = true;
        guidanceAtMs = millis();
        guidanceSource = GuidanceSource::UART;
      }
      cameraLineLength = 0;
    } else if (c != '\r' && cameraLineLength < sizeof(cameraLine) - 1) {
      cameraLine[cameraLineLength++] = c;
    } else if (cameraLineLength >= sizeof(cameraLine) - 1) {
      cameraLineLength = 0;
    }
  }
}

static void pollWifiPath() {
  const ggwifi::WifiPathDelivery delivery = wifiBridge.consumePathUpdate();
  if (!delivery.hasUpdate) return;
  if (guidanceSource == GuidanceSource::UART && isMotionActive(state)) {
    return;
  }
  guidanceSource = GuidanceSource::WIFI;
  if (delivery.freshnessBreakOccurred && isMotionActive(state)) {
    latchFault();
  }
  guidance = delivery.guidance;
  sequenceSeen = true;
  guidanceSeen = true;
  guidanceAtMs = delivery.rxMs;
}

static RangeSample measureSonar(uint8_t trigPin, uint8_t echoPin) {
  RangeSample sample;
  sample.sampled = true;
  sample.atMs = millis();
  digitalWrite(trigPin, LOW);
  delayMicroseconds(3);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);
  const uint32_t duration = pulseIn(echoPin, HIGH, kSonarTimeoutUs);
  if (duration > 0) {
    sample.cm = static_cast<float>(duration) * 0.0343f / 2.0f;
    sample.echo = true;
  }
  return sample;
}

static void pollSonars() {
  const uint32_t now = millis();
  if (static_cast<uint32_t>(now - lastSonarAtMs) < kSonarTriggerPeriodMs) return;
  lastSonarAtMs = now;
  if (sonarTurn == 0) rangeLeft = measureSonar(pins::sonarLeftTrig, pins::sonarLeftEcho);
  else rangeRight = measureSonar(pins::sonarRightTrig, pins::sonarRightEcho);
  sonarTurn = static_cast<uint8_t>(1 - sonarTurn);
}

static bool fresh(const RangeSample& sample, uint32_t now) {
  return sample.sampled && static_cast<uint32_t>(now - sample.atMs) <= kSonarFreshMs;
}

static uint8_t sonarByte(const RangeSample& sample, uint32_t now) {
  if (!fresh(sample, now) || !sample.echo) return kSonarByteNoEcho;
  if (sample.cm > 254.0f) return 254;
  if (sample.cm < 0.0f) return kSonarByteNoEcho;
  return static_cast<uint8_t>(sample.cm + 0.5f);
}

static uint8_t stateCode() { return static_cast<uint8_t>(state); }

static void sendStatus() {
  if (!statusCharacteristic || !phoneConnected) return;
  const uint32_t now = millis();
  const bool gpsFresh = gpsFix && static_cast<uint32_t>(now - gpsFixAtMs) <= kGpsFreshMs;
  uint8_t packet[16] = {};
  const bool inputsFresh = fresh(rangeLeft, now) && fresh(rangeRight, now) && guidanceSeen &&
                           ggwifi::isAgeWithin(now, guidanceAtMs, kGuidanceFreshMs) &&
                           guidance.confidence >= kMinimumPathConfidence;
  packet[0] = stateCode();
  packet[1] = static_cast<uint8_t>((gpsFresh ? 1 : 0) | (fresh(rangeLeft, now) && rangeLeft.echo ? 2 : 0) |
                                   (fresh(rangeRight, now) && rangeRight.echo ? 4 : 0) |
                                   (inputsFresh ? kStatusReadyToStart : 0));
  packet[2] = sonarByte(rangeLeft, now);
  packet[3] = sonarByte(rangeRight, now);
  packet[4] = static_cast<uint8_t>(guidance.confidence / 4);
  const int32_t lat = gpsFresh ? static_cast<int32_t>(gpsLatitude * 100000.0) : 0;
  const int32_t lon = gpsFresh ? static_cast<int32_t>(gpsLongitude * 100000.0) : 0;
  memcpy(packet + 5, &lat, sizeof(lat));
  memcpy(packet + 9, &lon, sizeof(lon));
  packet[13] = completedPasses;
  packet[14] = guidance.greenPermille > 255 ? 255 : static_cast<uint8_t>(guidance.greenPermille);
  packet[15] = haltedByCommand ? 1 : 0;
  statusCharacteristic->setValue(packet, sizeof(packet));
  statusCharacteristic->notify();
}

class RoverServerCallbacks : public BLEServerCallbacks {
  void onConnect(BLEServer*) override { phoneConnected = true; }
  void onDisconnect(BLEServer*) override {
    phoneConnected = false;
    portENTER_CRITICAL(&commandMux);
    pendingBleDisconnect = true;
    portEXIT_CRITICAL(&commandMux);
    BLEDevice::startAdvertising();
  }
};

class RoverCommandCallbacks : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* characteristic) override {
    const String value = characteristic->getValue();
    if (value.length() == 0) return;
    const uint8_t received = static_cast<uint8_t>(value[0]);
    if (received != kCommandStart && received != kCommandStop) return;
    portENTER_CRITICAL(&commandMux);
    // A pending Stop cannot be replaced by a Start before the control loop sees it.
    if (received == kCommandStop || pendingCommand != kCommandStop) pendingCommand = received;
    portEXIT_CRITICAL(&commandMux);
  }
};

static bool inputsFreshNow(uint32_t now) {
  return fresh(rangeLeft, now) && fresh(rangeRight, now) && guidanceSeen &&
         ggwifi::isAgeWithin(now, guidanceAtMs, kGuidanceFreshMs) &&
         guidance.confidence >= kMinimumPathConfidence;
}

static void startRowPassFor(RunOwner owner, uint32_t wifiLease = 0) {
  const uint32_t now = millis();
  if (motorTestLease != 0 || appliedRemoteDrive != ggwifi::RemoteDrive::None ||
      wifiBridge.remoteDrive(now) != ggwifi::RemoteDrive::None) return;
  if (owner == RunOwner::BLE) {
    if (!phoneConnected || guidanceSource != GuidanceSource::UART) return;
  } else if (owner == RunOwner::WIFI) {
    if (!wifiBridge.isLeaseActive(now, wifiLease) || guidanceSource != GuidanceSource::WIFI) return;
  } else {
    return;
  }
  if (!inputsFreshNow(now) ||
      (state != RoverState::STOPPED && state != RoverState::ROW_COMPLETE)) {
    return;
  }
  completedPasses = 0;
  gapEstimateMeters = 0.0f;
  turnaroundPausePending = false;
  haltedByCommand = false;
  runOwner = owner;
  runWifiLease = wifiLease;
  state = RoverState::PASS_OUT;
  allMotorsStop();
}

static void handlePhoneCommand() {
  portENTER_CRITICAL(&commandMux);
  const uint8_t bleCommand = pendingCommand;
  pendingCommand = 0;
  const bool bleDisconnected = pendingBleDisconnect;
  pendingBleDisconnect = false;
  portEXIT_CRITICAL(&commandMux);

  const ggwifi::WifiCommandDelivery wifiCmd = wifiBridge.consumeCommands();

  if (wifiCmd.stopRequested || bleCommand == kCommandStop ||
      (bleDisconnected && runOwner == RunOwner::BLE)) {
    setStopped();
    return;
  }

  if (wifiCmd.startLease != 0) {
    startRowPassFor(RunOwner::WIFI, wifiCmd.startLease);
  } else if (bleCommand == kCommandStart) {
    startRowPassFor(RunOwner::BLE);
  } else if (wifiCmd.motorTest != ggwifi::MotorTest::None && state == RoverState::STOPPED &&
             motorTestLease == 0) {
    const uint32_t now = millis();
    if (!wifiBridge.isLeaseActive(now, wifiCmd.motorTestLease)) return;
    const auto test = wifiCmd.motorTest;
    const bool left = test == ggwifi::MotorTest::LeftForward || test == ggwifi::MotorTest::LeftReverse;
    const bool forward = test == ggwifi::MotorTest::LeftForward || test == ggwifi::MotorTest::RightForward;
    motorTestLease = wifiCmd.motorTestLease;
    motorTestEndsAt = now + 450;
    drive(left ? 300 : 0, left ? 0 : 300, forward);
  }
}

static void updateMotion() {
  const uint32_t now = millis();
  if (motorTestLease != 0) {
    if (static_cast<int32_t>(now - motorTestEndsAt) >= 0 || !wifiBridge.isLeaseActive(now, motorTestLease)) {
      setStopped();
    }
    return;
  }
  if (state == RoverState::STOPPED || state == RoverState::ROW_COMPLETE) {
    const auto direction = wifiBridge.remoteDrive(now);
    constexpr uint16_t fullSpeed = 1000;
    switch (direction) {
      case ggwifi::RemoteDrive::Forward: drive(fullSpeed, fullSpeed, true); break;
      case ggwifi::RemoteDrive::Reverse: drive(fullSpeed, fullSpeed, false); break;
      case ggwifi::RemoteDrive::Left: drive(0, fullSpeed, true); break;
      case ggwifi::RemoteDrive::Right: drive(fullSpeed, 0, true); break;
      case ggwifi::RemoteDrive::None: allMotorsStop(); break;
    }
    appliedRemoteDrive = direction;
    return;
  }
  if (state == RoverState::FAULT) {
    allMotorsStop();
    return;
  }
  if (runOwner == RunOwner::BLE) {
    if (!phoneConnected) {
      setStopped();
      return;
    }
  } else if (runOwner == RunOwner::WIFI) {
    if (!wifiBridge.isLeaseActive(now, runWifiLease)) {
      setStopped();
      return;
    }
  } else {
    setStopped();
    return;
  }
  if (!guidanceSeen || !ggwifi::isAgeWithin(now, guidanceAtMs, kGuidanceFreshMs)) {
    latchFault();
    return;
  }

  const bool sonarFresh = fresh(rangeLeft, now) && fresh(rangeRight, now);
  if (!sonarFresh) {
    latchFault();
    return;
  }

  // Keep servicing BLE, camera, GPS and sonar during the brief stopped pause.
  // A blocking delay here can make otherwise healthy guidance appear stale.
  if (turnaroundPausePending) {
    allMotorsStop();
    if (static_cast<int32_t>(now - turnaroundPauseUntilMs) < 0) return;
    turnaroundPausePending = false;
  }

  const bool noEchoEither = !rangeLeft.echo || !rangeRight.echo;
  const bool plantsVisible = guidance.greenPermille >= kPlantVisiblePermille;
  const bool blankGapCandidate = noEchoEither && !plantsVisible;

  if (state == RoverState::PASS_OUT || state == RoverState::PASS_RETURN) {
    if (blankGapCandidate) {
      state = (state == RoverState::PASS_OUT) ? RoverState::GAP_OUT : RoverState::GAP_RETURN;
      gapEstimateMeters = 0.0f;
      gapLastIntegrateMs = now;
    } else if (guidance.confidence >= kMinimumPathConfidence) {
      int32_t steering = guidance.steering;
      if (state == RoverState::PASS_RETURN) steering = -steering;
      int32_t left = static_cast<int32_t>(kCruisePermille) + steering * 3 / 5;
      int32_t right = static_cast<int32_t>(kCruisePermille) - steering * 3 / 5;
      if (left < 100) left = 100;
      if (right < 100) right = 100;
      if (left > 400) left = 400;
      if (right > 400) right = 400;
      drive(static_cast<uint16_t>(left), static_cast<uint16_t>(right), state == RoverState::PASS_OUT);
    } else {
      latchFault();
    }
    return;
  }

  if (state == RoverState::GAP_OUT || state == RoverState::GAP_RETURN) {
    if (plantsVisible && guidance.confidence >= kMinimumPathConfidence) {
      state = (state == RoverState::GAP_OUT) ? RoverState::PASS_OUT : RoverState::PASS_RETURN;
      gapEstimateMeters = 0.0f;
      drive(kCruisePermille, kCruisePermille, state == RoverState::PASS_OUT);
      return;
    }
    const uint32_t elapsed = static_cast<uint32_t>(now - gapLastIntegrateMs);
    gapLastIntegrateMs = now;
    gapEstimateMeters += (static_cast<float>(kGapCrawlPermille) / 1000.0f) *
                          kNominalFullSpeedMps * static_cast<float>(elapsed) / 1000.0f;
    drive(kGapCrawlPermille, kGapCrawlPermille, state == RoverState::GAP_OUT);
    if (gapEstimateMeters >= kRequiredBlankGapMeters) {
      allMotorsStop();
      if (state == RoverState::GAP_OUT) {
        completedPasses = 1;
        state = RoverState::PASS_RETURN;
        turnaroundPauseUntilMs = now + kTurnaroundPauseMs;
        turnaroundPausePending = true;
      } else {
        completedPasses = 2;
        runOwner = RunOwner::NONE;
        state = RoverState::ROW_COMPLETE;
      }
      gapEstimateMeters = 0.0f;
    }
  }
}

static void publishWifiStatusSnapshot() {
  ggwifi::StatusSnapshot snap;
  snap.state = stateCode();
  snap.completedPasses = completedPasses;
  snap.source = static_cast<uint8_t>(guidanceSource);
  snap.haltedByCommand = haltedByCommand;
  snap.remoteDrive = appliedRemoteDrive;
  snap.inMotion = isMotionActive(state) || motorTestLease != 0 ||
                  appliedRemoteDrive != ggwifi::RemoteDrive::None;
  snap.guidanceSeen = guidanceSeen;
  snap.guidanceAtMs = guidanceAtMs;
  snap.confidence = guidance.confidence;
  snap.greenPermille = guidance.greenPermille;
  snap.leftSampled = rangeLeft.sampled;
  snap.leftEcho = rangeLeft.echo;
  snap.leftAtMs = rangeLeft.atMs;
  snap.leftCm = rangeLeft.cm;
  snap.rightSampled = rangeRight.sampled;
  snap.rightEcho = rangeRight.echo;
  snap.rightAtMs = rangeRight.atMs;
  snap.rightCm = rangeRight.cm;
  wifiBridge.publishSnapshot(snap);
}

void setup() {
  Serial.begin(115200);
  pinMode(pins::motorLeftDir, OUTPUT);
  pinMode(pins::motorRightDir, OUTPUT);
  pinMode(pins::sonarLeftTrig, OUTPUT);
  pinMode(pins::sonarRightTrig, OUTPUT);
  pinMode(pins::sonarLeftEcho, INPUT);
  pinMode(pins::sonarRightEcho, INPUT);
  digitalWrite(pins::sonarLeftTrig, LOW);
  digitalWrite(pins::sonarRightTrig, LOW);
  ledcAttach(pins::motorLeftPwm, kMotorPwmHz, kMotorPwmBits);
  ledcAttach(pins::motorRightPwm, kMotorPwmHz, kMotorPwmBits);
  allMotorsStop();
  cameraLink.begin(115200, SERIAL_8N1, pins::cameraRx, pins::cameraTx);
  gpsLink.begin(9600, SERIAL_8N1, pins::gpsRx, pins::gpsTx);

  BLEDevice::init("GreenGuard Rover");
  BLEDevice::setMTU(64);
  bleServer = BLEDevice::createServer();
  bleServer->setCallbacks(new RoverServerCallbacks());
  BLEService* service = bleServer->createService(kServiceUuid);
  BLECharacteristic* command = service->createCharacteristic(
      kCommandUuid, BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
  command->setCallbacks(new RoverCommandCallbacks());
  statusCharacteristic = service->createCharacteristic(
      kStatusUuid, BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
  statusCharacteristic->addDescriptor(new BLE2902());
  uint8_t stopped[16] = {};
  statusCharacteristic->setValue(stopped, sizeof(stopped));
  service->start();
  BLEAdvertising* advertising = BLEDevice::getAdvertising();
  advertising->addServiceUUID(kServiceUuid);
  advertising->start();
  ggwifi::beginWifiAndHttp(wifiBridge);
  publishWifiStatusSnapshot();
  Serial.println("GreenGuard main controller ready; motors remain stopped until phone Start.");
}

void loop() {
  pollCamera();
  pollWifiPath();
  pollGps();
  pollSonars();
  handlePhoneCommand();
  updateMotion();
  publishWifiStatusSnapshot();
  const uint32_t now = millis();
  if (static_cast<uint32_t>(now - lastStatusAtMs) >= kStatusPeriodMs) {
    lastStatusAtMs = now;
    sendStatus();
  }
}
