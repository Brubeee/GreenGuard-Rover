import { opaqueId } from "./core.mjs";
import { StationaryCaptureCoordinatorV3, makeDevelopmentCaptureOffer } from "./capture-workflow-v3.mjs";
import { createDevelopmentV3Adapter, makeSyntheticStationaryStatus } from "./service-adapter-v3.mjs";

const nowMonotonic = () => globalThis.performance?.now?.() ?? 0;
const DEMO_TIMEOUT_MS = 30000;

/**
 * Create a local-only v3 walkthrough. The post-consent status and receipt are
 * deliberately synthetic; this factory has no live device or transport path.
 */
export function createDevelopmentV3CaptureDemo({
  store,
  camera,
  consent,
  getFieldId,
  normalize,
  monotonicNowMs = nowMonotonic,
  phoneSessionId = opaqueId(),
  ownerId = opaqueId(),
} = {}) {
  if (typeof consent !== "function") throw new TypeError("A user consent callback is required for the v3 development demo.");
  const service = createDevelopmentV3Adapter({
    monotonicNowMs,
    receiptProvider: ({ resultMessage }) => service.makeReceiptFor(resultMessage),
  });
  const captureService = {
    ...service,
    async getFreshStatus({ origin, afterStatusSeq, signal }) {
      // The coordinator requests status after recording when consent resolved.
      const sentUptimeMs = Math.max(0, Math.floor(monotonicNowMs()));
      service.setStatus(makeSyntheticStationaryStatus({
        deviceId: origin.device_id,
        bootId: origin.boot_id,
        inspectionSessionId: origin.inspection_session_id,
        statusSeq: Number(afterStatusSeq) + 1,
        envelopeSeq: 2,
        sentUptimeMs,
        sampledAtUptimeMs: Math.max(0, sentUptimeMs - 1),
        evidenceId: `synthetic-evidence-${origin.request_id.slice(0, 24)}`,
      }));
      return service.getFreshStatus({ signal });
    },
  };

  const coordinator = new StationaryCaptureCoordinatorV3({
    store,
    camera,
    service: captureService,
    consent,
    getFieldId,
    normalize,
    phoneSessionId,
    ownerId,
    timeoutMs: DEMO_TIMEOUT_MS,
    // This demo has synthetic status and a native picker that takes human time.
    maxStatusAgeMs: DEMO_TIMEOUT_MS,
  });

  let requestSequence = 0;
  return Object.freeze({
    service,
    async requestPhoto() {
      requestSequence++;
      const origin = {
        device_id: "dev-rover",
        // Each example starts a new synthetic boot so the demo offer uses a
        // fresh per-boot message sequence.
        boot_id: opaqueId(),
        inspection_session_id: opaqueId(),
        request_id: opaqueId(),
      };
      const offer = makeDevelopmentCaptureOffer(origin, {
        statusSeq: Math.max(1, requestSequence * 2 - 1),
        sentUptimeMs: Math.max(0, Math.floor(monotonicNowMs())),
      });
      return coordinator.handleOffer(offer);
    },
    retryPendingResults(fieldId = null) {
      return coordinator.retryPendingResults(fieldId);
    },
    recoverInterruptedCaptures() {
      return coordinator.recoverInterruptedCaptures();
    },
    async pendingResultCount(fieldId = null) {
      return (await store.listPendingStationaryCaptures(fieldId)).length;
    },
    setDeliveryAvailable(available) {
      service.setDeliveryAvailable(available === true);
    },
    close() {
      coordinator.close();
    },
  });
}
