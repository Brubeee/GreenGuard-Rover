import test from "node:test";
import assert from "node:assert/strict";
import {
  buildSpokenClassificationText,
  buildSpokenCountText,
  buildSpokenObservationSummary,
  createSpeechController,
  selectLocalVoice,
} from "../speech.mjs";

test("selectLocalVoice prioritizes localService=true, avoids localService=false, and falls back honestly", () => {
  const remoteHindi = { name: "Cloud Hindi", lang: "hi-IN", localService: false, default: true };
  const localEnglish = { name: "Local English", lang: "en-IN", localService: true, default: false };
  const localHindi = { name: "Local Hindi", lang: "hi-IN", localService: true, default: false };
  const localGujarati = { name: "Local Gujarati", lang: "gu-IN", localService: true, default: false };

  assert.equal(selectLocalVoice([remoteHindi], "hi"), null, "remote-only voices are never chosen");
  assert.deepEqual(
    selectLocalVoice([remoteHindi, localEnglish], "hi"),
    { voice: localEnglish, matchedLocale: false, fallbackLang: "en" },
    "falls back to local English when only remote Hindi exists",
  );
  assert.deepEqual(
    selectLocalVoice([remoteHindi, localEnglish, localHindi], "hi"),
    { voice: localHindi, matchedLocale: true, fallbackLang: null },
  );
  assert.deepEqual(
    selectLocalVoice([localEnglish, localGujarati], "gu"),
    { voice: localGujarati, matchedLocale: true, fallbackLang: null },
  );
});

test("spoken strings require explicit phrasing and omit field names, notes, and photo labels", () => {
  const modelText = buildSpokenClassificationText({
    lang: "en",
    plantLabel: "Tomato",
    classLabel: "Early blight",
    confidencePercent: 84,
  });
  assert.match(modelText.toLowerCase(), /possible model match/);
  assert.match(modelText, /Tomato/);
  assert.match(modelText, /Early blight/);

  const countText = buildSpokenCountText({ lang: "en", count: 6 });
  assert.match(countText.toLowerCase(), /count is 6 visible plants in this photo/);

  const summary = buildSpokenObservationSummary({
    lang: "hi",
    modelResult: { plantLabel: "Tomato", classLabel: "Healthy", confidence: 0.9 },
    count: 0,
  });
  assert.match(summary, /संभावित मॉडल मिलान/);
  assert.match(summary, /0 दिखाई देने वाले पौधे/);
});

test("speech controller cancels prior utterances, ignores stale callbacks, and reports unavailable voices", async () => {
  class FakeUtterance {
    constructor(text) {
      this.text = text;
      this.voice = null;
      this.lang = "";
      this.onend = null;
      this.onerror = null;
    }
  }

  const spoken = [];
  let cancelCount = 0;
  const voices = [{ name: "Local EN", lang: "en-US", localService: true, default: true }];
  const fakeSynth = {
    getVoices: () => voices,
    cancel: () => { cancelCount++; },
    speak: (utterance) => { spoken.push(utterance); },
  };
  const states = [];
  const controller = createSpeechController({
    synth: fakeSynth,
    Utterance: FakeUtterance,
    onStateChange: (state) => states.push(state),
  });

  const first = await controller.speak({
    scope: "model",
    language: "en",
    localizedText: "First",
    englishFallbackText: "First",
  });
  assert.equal(first.ok, true);
  assert.equal(controller.isSpeaking("model"), true);

  const second = await controller.speak({
    scope: "count",
    language: "en",
    localizedText: "Second",
    englishFallbackText: "Second",
  });
  assert.equal(second.ok, true);
  assert.equal(controller.isSpeaking("count"), true);
  assert.ok(cancelCount >= 2);

  // Stale onend from the first utterance must not clear the second utterance's speaking state.
  spoken[0].onend();
  assert.equal(controller.isSpeaking("count"), true);

  spoken[1].onend();
  assert.equal(controller.isSpeaking(), false);

  const unavailableController = createSpeechController({
    synth: { getVoices: () => [{ name: "Remote", lang: "en-US", localService: false }], cancel() {}, speak() {} },
    Utterance: FakeUtterance,
  });
  const missing = await unavailableController.speak({
    scope: "model",
    language: "en",
    localizedText: "Test",
    englishFallbackText: "Test",
  });
  assert.deepEqual(missing, { ok: false, reason: "voice-unavailable", usedFallback: false });
});

test("changing the photo can cancel speech while the local voices are still loading", async () => {
  const synth = new EventTarget();
  const spoken = [];
  let voices = [];
  synth.getVoices = () => voices;
  synth.speak = (utterance) => spoken.push(utterance);
  const controller = createSpeechController({ synth, Utterance: class {} });
  const pending = controller.speak({ scope: "count", language: "en", localizedText: "Old photo count" });
  assert.equal(controller.isSpeaking("count"), true);
  controller.stop();
  voices = [{ name: "Local", lang: "en-US", localService: true }];
  synth.dispatchEvent(new Event("voiceschanged"));
  assert.equal((await pending).reason, "cancelled");
  assert.deepEqual(spoken, []);
});
