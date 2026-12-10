const MAX_MARKS = 2000;
const MAX_COUNT = 10000;

export async function computeBlobSha256(blob) {
  if (!(blob instanceof Blob) || !globalThis.crypto?.subtle) return null;
  const digest = await globalThis.crypto.subtle.digest("SHA-256", await blob.arrayBuffer());
  return Array.from(new Uint8Array(digest), (byte) => byte.toString(16).padStart(2, "0")).join("");
}

function roundCoord(value) {
  return Math.round(Math.min(1, Math.max(0, value)) * 1_000_000) / 1_000_000;
}

export function normalizeMarks(marks) {
  if (!Array.isArray(marks)) return [];
  const clean = [];
  for (const point of marks) {
    if (!point || typeof point !== "object" || Array.isArray(point)) continue;
    if (typeof point.x !== "number" || typeof point.y !== "number") continue;
    if (!Number.isFinite(point.x) || !Number.isFinite(point.y)) continue;
    if (point.x < 0 || point.x > 1 || point.y < 0 || point.y > 1) continue;
    clean.push({ x: roundCoord(point.x), y: roundCoord(point.y) });
    if (clean.length >= MAX_MARKS) break;
  }
  return clean;
}

export function createEmptyPlantCountState() {
  return {
    provisionalActive: false,
    marks: [],
    extraCount: 0,
    suggestedCount: null,
    confirmedCount: null,
    confirmedAt: null,
    undoStack: [],
    busy: false,
    error: null,
  };
}

export function totalPlantCount(countState) {
  if (!countState) return null;
  if (!countState.provisionalActive && countState.confirmedCount === null) return null;
  return countState.marks.length + countState.extraCount;
}

export function pointerPointToNormalized(clientX, clientY, rect) {
  if (!rect || !Number.isFinite(rect.width) || !Number.isFinite(rect.height) || rect.width <= 0 || rect.height <= 0) {
    return null;
  }
  if (!Number.isFinite(clientX) || !Number.isFinite(clientY)) return null;
  return {
    x: roundCoord((clientX - rect.left) / rect.width),
    y: roundCoord((clientY - rect.top) / rect.height),
  };
}

export function findNearestMarkIndex(marks, point, rect, maxDistancePx = 22) {
  if (!point || !rect || rect.width <= 0 || rect.height <= 0 || !Array.isArray(marks)) return -1;
  let bestIndex = -1;
  let bestDistance = maxDistancePx;
  for (let i = 0; i < marks.length; i++) {
    const dx = (marks[i].x - point.x) * rect.width;
    const dy = (marks[i].y - point.y) * rect.height;
    const distance = Math.hypot(dx, dy);
    if (distance <= bestDistance) {
      bestDistance = distance;
      bestIndex = i;
    }
  }
  return bestIndex;
}

function pushUndoSnapshot(countState) {
  if (!countState.provisionalActive && countState.confirmedCount === null) return countState.undoStack;
  return [...countState.undoStack.slice(-29), {
    marks: countState.marks.map((mark) => ({ x: mark.x, y: mark.y })),
    extraCount: countState.extraCount,
  }];
}

export function applySuggestedCenters(countState, centers) {
  const marks = normalizeMarks(centers);
  return {
    ...countState,
    provisionalActive: true,
    marks,
    extraCount: 0,
    suggestedCount: marks.length,
    confirmedCount: null,
    confirmedAt: null,
    undoStack: pushUndoSnapshot(countState),
    busy: false,
    error: null,
  };
}

export function applyMarkTap(countState, point, rect, maxDistancePx = 22) {
  if (!point) return countState;
  const hitIndex = findNearestMarkIndex(countState.marks, point, rect, maxDistancePx);
  let nextMarks;
  if (hitIndex >= 0) {
    nextMarks = countState.marks.filter((_, index) => index !== hitIndex);
  } else {
    if (countState.marks.length + countState.extraCount >= MAX_COUNT || countState.marks.length >= MAX_MARKS) {
      return countState;
    }
    nextMarks = [...countState.marks, { x: roundCoord(point.x), y: roundCoord(point.y) }];
  }
  return {
    ...countState,
    provisionalActive: true,
    marks: nextMarks,
    confirmedCount: null,
    confirmedAt: null,
    undoStack: pushUndoSnapshot(countState),
    error: null,
  };
}

export function adjustCountBy(countState, delta) {
  if (delta !== 1 && delta !== -1) return countState;
  const currentTotal = countState.marks.length + countState.extraCount;
  if (delta === -1) {
    if (!countState.provisionalActive && countState.confirmedCount === null) return countState;
    if (currentTotal <= 0) return countState;
    const undoStack = pushUndoSnapshot(countState);
    if (countState.extraCount > 0) {
      return {
        ...countState,
        provisionalActive: true,
        extraCount: countState.extraCount - 1,
        confirmedCount: null,
        confirmedAt: null,
        undoStack,
        error: null,
      };
    }
    return {
      ...countState,
      provisionalActive: true,
      marks: countState.marks.slice(0, -1),
      confirmedCount: null,
      confirmedAt: null,
      undoStack,
      error: null,
    };
  }
  if (currentTotal >= MAX_COUNT) return countState;
  return {
    ...countState,
    provisionalActive: true,
    extraCount: countState.extraCount + 1,
    confirmedCount: null,
    confirmedAt: null,
    undoStack: pushUndoSnapshot(countState),
    error: null,
  };
}

export function parseManualCountInput(rawValue) {
  const trimmed = String(rawValue ?? "").trim();
  if (!/^\d+$/.test(trimmed)) return null;
  const parsed = Number(trimmed);
  if (!Number.isSafeInteger(parsed) || parsed < 0 || parsed > MAX_COUNT) return null;
  return parsed;
}

export function setManualCountValue(countState, rawValue) {
  const target = parseManualCountInput(rawValue);
  if (target === null) return countState;
  const undoStack = pushUndoSnapshot(countState);
  const nextMarks = target < countState.marks.length ? countState.marks.slice(0, target) : countState.marks;
  const nextExtra = Math.max(0, target - nextMarks.length);
  return {
    ...countState,
    provisionalActive: true,
    marks: nextMarks,
    extraCount: nextExtra,
    confirmedCount: null,
    confirmedAt: null,
    undoStack,
    error: null,
  };
}

export function clearCountMarks(countState) {
  return {
    ...countState,
    provisionalActive: true,
    marks: [],
    extraCount: 0,
    confirmedCount: null,
    confirmedAt: null,
    undoStack: pushUndoSnapshot(countState),
    error: null,
  };
}

export function undoCountEdit(countState) {
  if (!countState.undoStack.length) return countState;
  const previous = countState.undoStack.at(-1);
  return {
    ...countState,
    provisionalActive: true,
    marks: previous.marks.map((mark) => ({ x: mark.x, y: mark.y })),
    extraCount: previous.extraCount,
    confirmedCount: null,
    confirmedAt: null,
    undoStack: countState.undoStack.slice(0, -1),
    error: null,
  };
}

export function confirmPlantCount(countState, now = new Date().toISOString()) {
  if (!countState.provisionalActive && countState.confirmedCount === null) return countState;
  const total = countState.marks.length + countState.extraCount;
  return {
    ...countState,
    provisionalActive: true,
    confirmedCount: total,
    confirmedAt: now,
    error: null,
  };
}

export function toConfirmedPlantCountRecord(countState) {
  if (!countState || !Number.isSafeInteger(countState.confirmedCount) || countState.confirmedCount < 0) {
    return null;
  }
  const marks = normalizeMarks(countState.marks);
  const count = countState.confirmedCount;
  if (marks.length > count) return null;
  return {
    version: 1,
    scope: "single-photo-visible-plants",
    count,
    suggestedCount: Number.isSafeInteger(countState.suggestedCount) && countState.suggestedCount >= 0 ? countState.suggestedCount : null,
    markedCount: marks.length,
    manualAdjustment: count - marks.length,
    marks,
    confirmedAt: typeof countState.confirmedAt === "string" && Number.isFinite(Date.parse(countState.confirmedAt))
      ? countState.confirmedAt
      : new Date().toISOString(),
  };
}

export function buildDraftPlantCountPayload({ countState, fieldId, photoSha256, photoSize, photoType }) {
  if (!countState || (!countState.provisionalActive && countState.confirmedCount === null)) return null;
  if (typeof fieldId !== "string" || !fieldId) return null;
  if (typeof photoSha256 !== "string" || !/^[0-9a-f]{64}$/.test(photoSha256)) return null;
  if (!Number.isSafeInteger(photoSize) || photoSize <= 0 || typeof photoType !== "string") return null;
  const marks = normalizeMarks(countState.marks);
  const extraCount = Number.isSafeInteger(countState.extraCount) && countState.extraCount >= 0 ? countState.extraCount : 0;
  const total = marks.length + extraCount;
  const confirmedCount = Number.isSafeInteger(countState.confirmedCount) && countState.confirmedCount === total
    ? countState.confirmedCount
    : null;
  return {
    version: 1,
    fieldId,
    photoSha256,
    photoSize,
    photoType,
    marks,
    extraCount,
    suggestedCount: Number.isSafeInteger(countState.suggestedCount) && countState.suggestedCount >= 0 ? countState.suggestedCount : null,
    confirmedCount,
    confirmedAt: confirmedCount !== null ? countState.confirmedAt : null,
  };
}

export function restoreDraftPlantCount({ draftPlantCount, fieldId, photoBlob, actualPhotoSha256 }) {
  if (!draftPlantCount || typeof draftPlantCount !== "object" || Array.isArray(draftPlantCount)) return null;
  if (!(photoBlob instanceof Blob)) return null;
  if (typeof fieldId !== "string" || !fieldId || draftPlantCount.fieldId !== fieldId) return null;
  if (typeof actualPhotoSha256 !== "string" || !/^[0-9a-f]{64}$/.test(actualPhotoSha256)) return null;
  if (draftPlantCount.photoSha256 !== actualPhotoSha256) return null;
  if (draftPlantCount.photoSize !== photoBlob.size || draftPlantCount.photoType !== photoBlob.type) return null;
  if (!Array.isArray(draftPlantCount.marks)) return null;
  const marks = normalizeMarks(draftPlantCount.marks);
  if (marks.length !== draftPlantCount.marks.length) return null;
  const extraCount = draftPlantCount.extraCount ?? 0;
  if (!Number.isSafeInteger(extraCount) || extraCount < 0 || marks.length + extraCount > MAX_COUNT) return null;
  const suggestedCount = draftPlantCount.suggestedCount ?? null;
  if (suggestedCount !== null && (!Number.isSafeInteger(suggestedCount) || suggestedCount < 0 || suggestedCount > MAX_COUNT)) {
    return null;
  }
  const total = marks.length + extraCount;
  const confirmedCount = draftPlantCount.confirmedCount ?? null;
  if (confirmedCount !== null && confirmedCount !== total) return null;
  const confirmedAt = confirmedCount !== null
    && typeof draftPlantCount.confirmedAt === "string"
    && Number.isFinite(Date.parse(draftPlantCount.confirmedAt))
    ? draftPlantCount.confirmedAt
    : null;
  if (confirmedCount !== null && !confirmedAt) return null;

  return {
    provisionalActive: true,
    marks,
    extraCount,
    suggestedCount,
    confirmedCount,
    confirmedAt,
    undoStack: [],
    busy: false,
    error: null,
  };
}
