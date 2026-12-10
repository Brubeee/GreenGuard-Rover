const MAX_EDGE = 384;

function isVegetation(red, green, blue, alpha) {
  const brightness = red + green + blue;
  return alpha >= 128 && green >= 35 && green - red >= 9 && green - blue >= 7
    && (2 * green - red - blue) >= 0.14 * brightness;
}

// A visible green region is only a suggestion. The user checks that each mark
// corresponds to one plant of the field crop before saving a count.
export function findPlantCenters({ width, height, data }) {
  if (!Number.isInteger(width) || !Number.isInteger(height) || width < 1 || height < 1
      || width > MAX_EDGE || height > MAX_EDGE || data?.length !== width * height * 4) {
    throw new TypeError("The photo could not be prepared for plant counting.");
  }
  const pixels = width * height;
  const vegetation = new Uint8Array(pixels);
  for (let index = 0; index < pixels; index++) {
    const offset = index * 4;
    vegetation[index] = isVegetation(data[offset], data[offset + 1], data[offset + 2], data[offset + 3]);
  }

  const minimumArea = Math.max(9, Math.ceil(pixels * 0.00055));
  const maximumArea = pixels * 0.38;
  const queue = new Uint32Array(pixels);
  const centers = [];
  for (let origin = 0; origin < pixels; origin++) {
    if (!vegetation[origin]) continue;
    vegetation[origin] = 0;
    queue[0] = origin;
    let area = 1;
    let totalX = 0;
    let totalY = 0;
    let left = width;
    let right = 0;
    let top = height;
    let bottom = 0;
    for (let head = 0; head < area; head++) {
      const index = queue[head];
      const x = index % width;
      const y = Math.floor(index / width);
      totalX += x;
      totalY += y;
      left = Math.min(left, x);
      right = Math.max(right, x);
      top = Math.min(top, y);
      bottom = Math.max(bottom, y);
      for (let row = Math.max(0, y - 1); row <= Math.min(height - 1, y + 1); row++) {
        for (let col = Math.max(0, x - 1); col <= Math.min(width - 1, x + 1); col++) {
          const neighbor = row * width + col;
          if (!vegetation[neighbor]) continue;
          vegetation[neighbor] = 0;
          queue[area++] = neighbor;
        }
      }
    }
    if (area < minimumArea || area > maximumArea || right - left < 2 || bottom - top < 2) continue;
    centers.push({ x: (totalX / area + 0.5) / width, y: (totalY / area + 0.5) / height });
  }
  return centers;
}

export async function suggestPlantCenters(photoBlob) {
  if (!(photoBlob instanceof Blob) || !photoBlob.type.startsWith("image/")) {
    throw new TypeError("Add a photo to count visible plants.");
  }
  if (typeof createImageBitmap !== "function") {
    throw new Error("This browser cannot prepare plant-count suggestions. You can enter a count yourself.");
  }
  const image = await createImageBitmap(photoBlob);
  try {
    const scale = Math.min(1, MAX_EDGE / Math.max(image.width, image.height));
    const canvas = document.createElement("canvas");
    canvas.width = Math.max(1, Math.round(image.width * scale));
    canvas.height = Math.max(1, Math.round(image.height * scale));
    const context = canvas.getContext("2d", { willReadFrequently: true });
    if (!context) throw new Error("This browser cannot prepare plant-count suggestions.");
    context.drawImage(image, 0, 0, canvas.width, canvas.height);
    return findPlantCenters(context.getImageData(0, 0, canvas.width, canvas.height));
  } finally {
    image.close();
  }
}
