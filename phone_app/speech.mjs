import { activeLanguage, translate } from "./strings.mjs";

const LOCALE_PREFERENCES = Object.freeze({
  en: ["en-in", "en-us", "en-gb", "en"],
  hi: ["hi-in", "hi"],
  gu: ["gu-in", "gu"],
});

function normalizeTag(tag) {
  return String(tag ?? "").trim().toLowerCase().replaceAll("_", "-");
}

function findMatchingLocalVoice(localVoices, lang) {
  const code = activeLanguage(lang).lang;
  const prefs = LOCALE_PREFERENCES[code] ?? LOCALE_PREFERENCES.en;
  let best = null;
  let bestScore = -1;

  for (const voice of localVoices) {
    const vLang = normalizeTag(voice.lang);
    if (!vLang) continue;
    let langScore = -1;
    for (let i = 0; i < prefs.length; i++) {
      const pref = prefs[i];
      if (vLang === pref) {
        langScore = 100 - i * 10;
        break;
      }
      if (vLang === pref.split("-")[0] || vLang.startsWith(`${pref.split("-")[0]}-`)) {
        langScore = Math.max(langScore, 50 - i * 5);
      }
    }
    if (langScore < 0) continue;
    const score = langScore + (voice.default === true ? 5 : 0);
    if (score > bestScore) {
      bestScore = score;
      best = voice;
    }
  }
  return best;
}

export function selectLocalVoice(voices, requestedLang) {
  if (!Array.isArray(voices) || voices.length === 0) return null;
  const localVoices = voices.filter((voice) => voice?.localService === true);
  if (localVoices.length === 0) return null;

  const lang = activeLanguage(requestedLang).lang;
  const exact = findMatchingLocalVoice(localVoices, lang);
  if (exact) return { voice: exact, matchedLocale: true, fallbackLang: null };

  if (lang !== "en") {
    const english = findMatchingLocalVoice(localVoices, "en");
    if (english) return { voice: english, matchedLocale: false, fallbackLang: "en" };
  }
  return null;
}

export function buildSpokenClassificationText({ lang, plantLabel, classLabel, confidencePercent }) {
  return translate(lang, "speechModelMatch", {
    plant: plantLabel,
    classLabel,
    confidence: confidencePercent,
  });
}

export function buildSpokenCountText({ lang, count }) {
  return translate(lang, "speechConfirmedCount", { count });
}

export function buildSpokenObservationSummary({ lang, modelResult = null, plantLabel = "", count = null }) {
  const parts = [];
  if (modelResult) {
    parts.push(buildSpokenClassificationText({
      lang,
      plantLabel: plantLabel || modelResult.plantLabel,
      classLabel: modelResult.classLabel,
      confidencePercent: Math.round(modelResult.confidence * 100),
    }));
  }
  if (Number.isSafeInteger(count) && count >= 0) {
    parts.push(buildSpokenCountText({ lang, count }));
  }
  return parts.join(" ");
}

function resolveVoices(synth, isCurrent) {
  const current = synth.getVoices();
  if (Array.isArray(current) && current.length > 0) return Promise.resolve(current);
  if (typeof synth.addEventListener !== "function") return Promise.resolve([]);
  return new Promise((resolve) => {
    let settled = false;
    let timer = null;
    const finish = () => {
      if (settled) return;
      settled = true;
      if (timer !== null) clearTimeout(timer);
      synth.removeEventListener?.("voiceschanged", onVoicesChanged);
      resolve(isCurrent() ? (synth.getVoices() ?? []) : []);
    };
    const onVoicesChanged = () => finish();
    synth.addEventListener("voiceschanged", onVoicesChanged, { once: true });
    timer = setTimeout(finish, 250);
  });
}

export function createSpeechController({
  synth = globalThis.speechSynthesis ?? null,
  Utterance = globalThis.SpeechSynthesisUtterance ?? null,
  onStateChange = () => {},
} = {}) {
  let token = 0;
  let speakingScope = null;

  function notify() {
    onStateChange({ speaking: speakingScope !== null, scope: speakingScope });
  }

  function stop() {
    token++;
    const wasSpeaking = speakingScope !== null;
    speakingScope = null;
    try { synth?.cancel?.(); } catch { /* Ignore synthesis cancel errors when unavailable. */ }
    if (wasSpeaking) notify();
  }

  async function speak({ scope, language, localizedText, englishFallbackText }) {
    const runToken = ++token;
    speakingScope = null;
    try { synth?.cancel?.(); } catch { /* Ignore synthesis cancel errors when unavailable. */ }
    notify();

    if (!localizedText && !englishFallbackText) {
      return { ok: false, reason: "nothing-to-read", usedFallback: false };
    }
    if (!synth || typeof synth.speak !== "function" || typeof synth.getVoices !== "function" || typeof Utterance !== "function") {
      return { ok: false, reason: "voice-unavailable", usedFallback: false };
    }

    speakingScope = scope ?? "default";
    notify();
    const voices = await resolveVoices(synth, () => runToken === token);
    if (runToken !== token) return { ok: false, reason: "cancelled", usedFallback: false };

    const selected = selectLocalVoice(voices, language);
    if (!selected) {
      speakingScope = null;
      notify();
      return { ok: false, reason: "voice-unavailable", usedFallback: false };
    }

    const text = selected.matchedLocale ? localizedText : (englishFallbackText || localizedText);
    const utterance = new Utterance(text);
    utterance.voice = selected.voice;
    utterance.lang = selected.voice.lang || (selected.matchedLocale ? (language === "hi" ? "hi-IN" : language === "gu" ? "gu-IN" : "en-US") : "en-US");

    utterance.onend = () => {
      if (runToken !== token) return;
      speakingScope = null;
      notify();
    };
    utterance.onerror = () => {
      if (runToken !== token) return;
      speakingScope = null;
      notify();
    };

    try {
      synth.speak(utterance);
      return {
        ok: true,
        usedFallback: !selected.matchedLocale,
        fallbackLang: selected.fallbackLang,
        voiceName: selected.voice.name ?? "",
      };
    } catch {
      if (runToken === token) {
        speakingScope = null;
        notify();
      }
      return { ok: false, reason: "speak-failed", usedFallback: false };
    }
  }

  return Object.freeze({
    speak,
    stop,
    isSpeaking: (scope = null) => scope === null ? speakingScope !== null : speakingScope === scope,
    currentScope: () => speakingScope,
  });
}
