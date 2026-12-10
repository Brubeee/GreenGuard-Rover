import { MODEL_CLASSES, plantForId } from "./model-provider.mjs";

const SIDE = 224;
const MODEL_URL = new URL("./models/greenguard_best_classifier.onnx", import.meta.url);
const WASM_DIR = new URL("./vendor/onnxruntime-web/", import.meta.url);
export const SOURCE_MODEL = "best.pt";
export const MODEL_ARTIFACT_SHA256 = "b7e8fefd17b098e706041d81dd255856c19170786efb0b73cb2a854f56e46f33";
let enginePromise;

async function loadEngine() {
  if (!globalThis.isSecureContext) throw new Error("Open GreenGuard from its HTTPS address to run the on-device photo model.");
  const ort = await import("./vendor/onnxruntime-web/ort.min.mjs");
  ort.env.wasm.wasmPaths = {
    mjs: new URL("ort-wasm-simd-threaded.mjs", WASM_DIR).href,
    wasm: new URL("ort-wasm-simd-threaded.wasm", WASM_DIR).href,
  };
  ort.env.wasm.numThreads = 1;
  const session = await ort.InferenceSession.create(MODEL_URL.href, {
    executionProviders: ["wasm"],
    executionMode: "sequential",
    graphOptimizationLevel: "all",
  });
  if (session.inputNames.length !== 1 || session.outputNames.length !== 1) {
    throw new Error("The local plant model has an unexpected input or output layout.");
  }
  return { ort, session };
}

function engine() {
  if (!enginePromise) enginePromise = loadEngine().catch((error) => {
    enginePromise = null;
    throw error;
  });
  return enginePromise;
}

function imagePixels(bitmap) {
  const width = bitmap.width;
  const height = bitmap.height;
  const cropSide = Math.min(width, height);
  if (cropSide < 32) throw new Error("Choose a larger photo of one leaf or plant.");
  const sourceX = Math.floor((width - cropSide) / 2);
  const sourceY = Math.floor((height - cropSide) / 2);
  const canvas = document.createElement("canvas");
  canvas.width = SIDE;
  canvas.height = SIDE;
  const context = canvas.getContext("2d", { willReadFrequently: true });
  if (!context) throw new Error("This browser cannot prepare a photo for the model.");
  context.imageSmoothingEnabled = true;
  context.imageSmoothingQuality = "high";
  context.drawImage(bitmap, sourceX, sourceY, cropSide, cropSide, 0, 0, SIDE, SIDE);
  const rgba = context.getImageData(0, 0, SIDE, SIDE).data;
  const plane = SIDE * SIDE;
  const input = new Float32Array(plane * 3);
  for (let pixel = 0, offset = 0; pixel < plane; pixel++, offset += 4) {
    input[pixel] = rgba[offset] / 255;
    input[plane + pixel] = rgba[offset + 1] / 255;
    input[plane * 2 + pixel] = rgba[offset + 2] / 255;
  }
  return input;
}

function softmax(logits) {
  let max = -Infinity;
  for (const value of logits) {
    if (!Number.isFinite(value)) throw new Error("The model returned a non-finite score.");
    if (value > max) max = value;
  }
  const scores = logits.map((value) => Math.exp(value - max));
  const sum = scores.reduce((total, score) => total + score, 0);
  if (!Number.isFinite(sum) || sum <= 0) throw new Error("The model could not score this photo.");
  return scores.map((score) => score / sum);
}

/** Classify the whole photo, then expose only the chosen plant's classes. */
export async function classifySelectedPlant({ photoBlob, plantId, now = new Date().toISOString() }) {
  const plant = plantForId(plantId);
  if (!plant) throw new RangeError("Choose one of the 14 plants supported by the supplied model.");
  if (!(photoBlob instanceof Blob) || !photoBlob.type.startsWith("image/")) throw new TypeError("Add a photo before running the plant model.");
  if (typeof createImageBitmap !== "function") throw new Error("This browser cannot read photos for on-device model use.");

  const bitmap = await createImageBitmap(photoBlob);
  let pixels;
  try { pixels = imagePixels(bitmap); }
  finally { bitmap.close?.(); }

  const { ort, session } = await engine();
  const inputName = session.inputNames[0];
  const outputName = session.outputNames[0];
  const input = new ort.Tensor("float32", pixels, [1, 3, SIDE, SIDE]);
  const output = await session.run({ [inputName]: input });
  const logits = output[outputName]?.data;
  if (!logits || logits.length !== MODEL_CLASSES.length) {
    throw new Error("The local model did not return the expected 38 plant classes.");
  }

  const probabilities = softmax(Array.from(logits));
  const overallBestIndex = probabilities.reduce((best, value, index) => value > probabilities[best] ? index : best, 0);
  if (MODEL_CLASSES[overallBestIndex].plant !== plant.id) {
    throw new Error(`No ${plant.label} details shown: the model's strongest result does not match the plant selected for this field. Check the field crop and photo, then try again.`);
  }
  const bestIndex = plant.classIndices.reduce((best, index) => probabilities[index] > probabilities[best] ? index : best, plant.classIndices[0]);
  const selectedPlantProbability = plant.classIndices.reduce((sum, index) => sum + probabilities[index], 0);
  return Object.freeze({
    version: 1,
    sourceModel: SOURCE_MODEL,
    artifactSha256: MODEL_ARTIFACT_SHA256,
    task: "whole-image-classification",
    plantId: plant.id,
    plantLabel: plant.label,
    classIndex: bestIndex,
    classLabel: MODEL_CLASSES[bestIndex].label,
    confidence: probabilities[bestIndex],
    selectedPlantProbability,
    createdAt: now,
  });
}
