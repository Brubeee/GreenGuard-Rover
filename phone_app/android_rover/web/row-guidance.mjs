const bounded = (value, min, max) => Math.round(Math.max(min, Math.min(value, max)));

// Keep the three-zone lower-frame calculation aligned with GreenGuardPath.ino.
export function inspectRow({ data, width, height }) {
  const counts = [0, 0, 0];
  const samples = [0, 0, 0];
  const inset = Math.floor(width / 12);
  for (let y = Math.floor(height * 42 / 100); y < Math.floor(height * 94 / 100); y += 2) {
    for (let x = inset; x < width - inset; x += 2) {
      const offset = (y * width + x) * 4;
      const zone = x < Math.floor(width * 38 / 100) ? 0 : x > Math.floor(width * 62 / 100) ? 2 : 1;
      const red = data[offset];
      const green = data[offset + 1];
      const blue = data[offset + 2];
      samples[zone]++;
      if (green > 38 && green > red * 1.12 && green > blue * 1.05) counts[zone]++;
    }
  }
  if (samples.some((count) => count === 0)) return { steering: 0, confidence: 0, green: 0 };
  const [left, center, right] = counts.map((count, zone) => count / samples[zone]);
  const total = counts.reduce((sum, count) => sum + count, 0) / samples.reduce((sum, count) => sum + count, 0);
  const score = Math.min(left, right) * 1200 + (1 - center) * 280 + total * 160;
  return {
    steering: bounded((left - right) * 850 / (left + right + 0.04), -1000, 1000),
    confidence: total < 0.015 ? 0 : bounded(score * (center > 0.55 ? 0.25 : 1), 0, 1000),
    green: bounded(total * 1000, 0, 1000),
  };
}

export function encodeGuidance(sequence, { steering, confidence, green }) {
  const body = `GG1,${sequence & 0xffff},${steering},${confidence},${green},`;
  let crc = 0xffff;
  for (const byte of body) {
    crc ^= byte.charCodeAt(0) << 8;
    for (let bit = 0; bit < 8; bit++) crc = ((crc << 1) ^ ((crc & 0x8000) ? 0x1021 : 0)) & 0xffff;
  }
  return `${body}${crc.toString(16).toUpperCase().padStart(4, "0")}\n`;
}
