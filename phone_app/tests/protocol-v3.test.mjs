import test from "node:test";
import assert from "node:assert/strict";
import { readFile } from "node:fs/promises";
import { decodeLine, encodeLine, ProtocolError } from "../protocol-v3.mjs";

const fixtures = JSON.parse(await readFile(new URL("../../protocol/fixtures/v3.json", import.meta.url), "utf8"));

test("browser-compatible v3 validator agrees with every shared valid fixture", () => {
  assert.equal(fixtures.protocol_version, 3);
  for (const fixture of fixtures.valid) {
    assert.deepEqual(decodeLine(encodeLine(fixture.message)), fixture.message, fixture.name);
  }
});

test("browser-compatible v3 validator rejects every shared invalid fixture", () => {
  for (const fixture of fixtures.invalid) {
    assert.throws(() => encodeLine(fixture.message), ProtocolError, fixture.name);
  }
});

test("v3 parser matches shared raw-number acceptance and rejection cases", () => {
  for (const fixture of fixtures.raw_valid) assert.doesNotThrow(() => decodeLine(fixture.line), fixture.name);
  for (const fixture of fixtures.raw_invalid) assert.throws(() => decodeLine(fixture.line), ProtocolError, fixture.name);
});

test("v3 parser rejects duplicate keys, invalid UTF-8, and oversized lines", () => {
  assert.throws(() => decodeLine('{"v":3,"v":3,"type":"inspection_command","source":"phone","session":"p","seq":1,"sent_uptime_ms":1,"payload":{}}'), /duplicate JSON key/);
  assert.throws(() => decodeLine(new Uint8Array([0xff])), ProtocolError);
  assert.throws(() => decodeLine(new Uint8Array(4097)), /maximum line size/);
});
