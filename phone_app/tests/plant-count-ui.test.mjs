import test from "node:test";
import assert from "node:assert/strict";
import {
  adjustCountBy,
  applyMarkTap,
  applySuggestedCenters,
  buildDraftPlantCountPayload,
  clearCountMarks,
  computeBlobSha256,
  confirmPlantCount,
  createEmptyPlantCountState,
  pointerPointToNormalized,
  restoreDraftPlantCount,
  setManualCountValue,
  toConfirmedPlantCountRecord,
  totalPlantCount,
  undoCountEdit,
} from "../plant-count-ui.mjs";

test("pointer coordinates map without distortion and tap toggles marks on or off", () => {
  const rect = { left: 20, top: 40, width: 200, height: 100 };
  const point = pointerPointToNormalized(120, 90, rect);
  assert.deepEqual(point, { x: 0.5, y: 0.5 });

  let state = createEmptyPlantCountState();
  state = applySuggestedCenters(state, [{ x: 0.25, y: 0.25 }, { x: 0.75, y: 0.75 }]);
  assert.equal(totalPlantCount(state), 2);
  assert.equal(state.suggestedCount, 2);
  assert.equal(state.confirmedCount, null);

  state = applyMarkTap(state, point, rect);
  assert.equal(state.marks.length, 3);
  assert.equal(totalPlantCount(state), 3);

  // Tapping near the mark at (0.25, 0.25) -> pixel (70, 65) removes it instead of adding.
  const nearFirst = pointerPointToNormalized(74, 68, rect);
  state = applyMarkTap(state, nearFirst, rect);
  assert.equal(state.marks.length, 2);
  assert.deepEqual(state.marks[0], { x: 0.75, y: 0.75 });

  state = undoCountEdit(state);
  assert.equal(state.marks.length, 3);
});

test("manual step/input controls, clear, zero confirmation, and no-count stay distinct", () => {
  let state = createEmptyPlantCountState();
  assert.equal(totalPlantCount(state), null);
  assert.equal(toConfirmedPlantCountRecord(state), null);

  state = adjustCountBy(state, 1);
  assert.equal(totalPlantCount(state), 1);
  assert.equal(state.confirmedCount, null);

  state = setManualCountValue(state, "4");
  assert.equal(totalPlantCount(state), 4);

  state = confirmPlantCount(state, "2026-10-14T10:00:00.000Z");
  assert.equal(state.confirmedCount, 4);
  assert.equal(toConfirmedPlantCountRecord(state).count, 4);

  // Editing after confirmation invalidates the previous confirmation.
  state = adjustCountBy(state, -1);
  assert.equal(state.confirmedCount, null);
  assert.equal(totalPlantCount(state), 3);

  // Clearing marks leaves a provisional 0 that can be explicitly confirmed as 0.
  state = clearCountMarks(state);
  assert.equal(totalPlantCount(state), 0);
  assert.equal(state.confirmedCount, null);
  state = confirmPlantCount(state, "2026-10-14T10:01:00.000Z");
  assert.equal(state.confirmedCount, 0);
  assert.equal(toConfirmedPlantCountRecord(state).count, 0);
});

test("draft plant count restores only when field and photo SHA-256 bind strictly", async () => {
  const photo = new Blob([new Uint8Array([1, 2, 3, 4, 5])], { type: "image/jpeg" });
  const otherPhoto = new Blob([new Uint8Array([9, 8, 7, 6, 5])], { type: "image/jpeg" });
  const sha = await computeBlobSha256(photo);
  const otherSha = await computeBlobSha256(otherPhoto);
  assert.match(sha, /^[0-9a-f]{64}$/);
  assert.notEqual(sha, otherSha);

  let state = applySuggestedCenters(createEmptyPlantCountState(), []);
  state = confirmPlantCount(state, "2026-10-14T10:00:00.000Z");
  const draftPayload = buildDraftPlantCountPayload({
    countState: state,
    fieldId: "field-1",
    photoSha256: sha,
    photoSize: photo.size,
    photoType: photo.type,
  });
  assert.equal(draftPayload.confirmedCount, 0);

  const restored = restoreDraftPlantCount({
    draftPlantCount: draftPayload,
    fieldId: "field-1",
    photoBlob: photo,
    actualPhotoSha256: sha,
  });
  assert.equal(restored.confirmedCount, 0);

  assert.equal(restoreDraftPlantCount({
    draftPlantCount: draftPayload,
    fieldId: "field-2",
    photoBlob: photo,
    actualPhotoSha256: sha,
  }), null, "mismatched field clears persisted count");

  assert.equal(restoreDraftPlantCount({
    draftPlantCount: draftPayload,
    fieldId: "field-1",
    photoBlob: otherPhoto,
    actualPhotoSha256: otherSha,
  }), null, "mismatched photo clears persisted count");

  assert.equal(restoreDraftPlantCount({
    draftPlantCount: draftPayload,
    fieldId: "field-1",
    photoBlob: null,
    actualPhotoSha256: null,
  }), null, "missing photo clears persisted count");
});
