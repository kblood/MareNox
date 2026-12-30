// The battle's picture on the page, as numbers. Pure: no DOM, so node can test the pointer's mapping (web/test/screen.test.mjs).
//
// The canvas has as many pixels as its box on the page has device pixels (CSS size x devicePixelRatio), so the browser
// does not stretch it. Its pixels are the picture's "dots". Each dot of the art is a whole number of device pixels:
// pictureScale(dpr) of them (1 at 1 and 1.25, 2 at 1.5 and 2, 3 at 3). A tile is TILE_DOTS dots at zoom 1, times the zoom
// and times the scale. Where the scale is not the device ratio, the tiles are a little smaller or larger on the page, and
// every dot stays whole and sharp.
//
//   pictureScale(dpr)                      the whole number of device pixels in a dot
//   backingSize(cssW, cssH, dpr)           the canvas's width and height in pixels
//   pointerDot(clientX, clientY, box, canvasW, canvasH)  a page point to the picture's dots (box: getBoundingClientRect())
//   dotToPage(x, y, box, canvasW, canvasH) the reverse: dots to a page point
//   tileAtDot(x, y, camera, tileDots)      the tile under a dot (camera: {x, y} in tiles; tileDots: dots a tile is)
//   cameraIn(x, y, canvasW, canvasH, tileDots, n)  the camera nearest x, y whose view stays inside a map of n x n tiles

export const TILE_DOTS = 32;

export function pictureScale(dpr) {
  const d = Number(dpr);
  return Number.isFinite(d) && d > 1 ? Math.max(1, Math.round(d)) : 1;
}

export function backingSize(cssW, cssH, dpr) {
  const d = Number(dpr) > 0 ? Number(dpr) : 1;
  return { w: Math.max(1, Math.round(cssW * d)), h: Math.max(1, Math.round(cssH * d)) };
}

// the dots of the canvas under a page point: the box is the CSS box on the page, the canvas has canvasW x canvasH dots
export function pointerDot(clientX, clientY, box, canvasW, canvasH) {
  return {
    x: ((clientX - box.left) * canvasW) / box.width,
    y: ((clientY - box.top) * canvasH) / box.height,
  };
}

export function dotToPage(x, y, box, canvasW, canvasH) {
  return {
    x: box.left + (x * box.width) / canvasW,
    y: box.top + (y * box.height) / canvasH,
  };
}

// the tile under a dot: the camera's tile at the dot's top-left corner, then the whole tile it is in
export function tileAtDot(x, y, camera, tileDots) {
  return {
    x: Math.floor(camera.x + x / tileDots),
    y: Math.floor(camera.y + y / tileDots),
  };
}

// the page point of the middle of tile (tx, ty)
export function tileCentrePage(tx, ty, camera, tileDots, box, canvasW, canvasH) {
  return dotToPage((tx + 0.5 - camera.x) * tileDots, (ty + 0.5 - camera.y) * tileDots, box, canvasW, canvasH);
}

// a map smaller than the view starts at the view's upper left corner
export function cameraIn(x, y, canvasW, canvasH, tileDots, n) {
  return {
    x: Math.max(0, Math.min(n - canvasW / tileDots, x)),
    y: Math.max(0, Math.min(n - canvasH / tileDots, y)),
  };
}
