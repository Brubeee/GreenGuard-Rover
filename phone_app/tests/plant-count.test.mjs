import assert from "node:assert/strict";
import test from "node:test";
import { findPlantCenters, suggestPlantCenters } from "../plant-count.mjs";

const soil = [140, 100, 68, 255];
const leaf = [43, 119, 52, 255];

function sample(width, height) {
  const data = new Uint8ClampedArray(width * height * 4);
  const paint = (color, x, y, w, h) => {
    for (let row = y; row < y + h; row++) {
      for (let col = x; col < x + w; col++) data.set(color, (row * width + col) * 4);
    }
  };
  paint(soil, 0, 0, width, height);
  return { width, height, data, paint };
}

test("marks separated green regions in uncropped image coordinates", () => {
  const frame = sample(120, 60);
  frame.paint(leaf, 5, 5, 10, 10);
  frame.paint(leaf, 90, 35, 20, 10);
  frame.paint(leaf, 50, 20, 2, 2);
  assert.deepEqual(findPlantCenters(frame), [{ x: 10 / 120, y: 10 / 60 }, { x: 100 / 120, y: 40 / 60 }]);
});

test("ignores transparent green, yellow soil, and a foreground color wash", () => {
  const frame = sample(80, 80);
  frame.paint([15, 137, 44, 0], 15, 15, 20, 20);
  frame.paint([182, 184, 88, 255], 40, 45, 30, 30);
  assert.deepEqual(findPlantCenters(frame), []);
  frame.paint(leaf, 0, 0, 80, 80);
  assert.deepEqual(findPlantCenters(frame), []);
});

test("touching vegetation stays one suggestion for human review", () => {
  const frame = sample(60, 60);
  frame.paint(leaf, 6, 6, 8, 8);
  frame.paint(leaf, 14, 14, 8, 8);
  assert.deepEqual(findPlantCenters(frame), [{ x: 14 / 60, y: 14 / 60 }]);
});

test("rejects invalid model inputs", async () => {
  assert.throws(() => findPlantCenters({ width: 10, height: 10, data: [] }), /could not be prepared/);
  await assert.rejects(suggestPlantCenters(new Blob(["text"], { type: "text/plain" })), /Add a photo/);
});
