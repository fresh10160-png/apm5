/* the LED window: seven segments a digit, the dark ones just visible. SPDX-License-Identifier: MPL-2.0 */
function leds(el, text) {
  const S = { 0: 63, 1: 6, 2: 91, 3: 79, 4: 102, 5: 109, 6: 125, 7: 7, 8: 127, 9: 111, "-": 64, P: 115, A: 119, O: 63, F: 113, E: 121, r: 80, d: 94, n: 84, o: 92, " ": 0 };
  const seg = ["M3 2H15L13 4.4H5Z", "M16 3V14.4L14.7 15.6 13.6 14.4V5.2Z", "M16 17.6V29L13.6 26.8V17.6L14.7 16.4Z", "M3 30H15L13 27.6H5Z", "M2 17.6 3.3 16.4 4.4 17.6V26.8L2 29Z", "M2 3 4.4 5.2V14.4L3.3 15.6 2 14.4Z", "M4 16 5.2 14.8H12.8L14 16 12.8 17.2H5.2Z"];
  const cells = [];
  for (const c of text) { if (c === "." && cells.length) cells[cells.length - 1].dot = true; else cells.push({ c, dot: false }); }
  el.innerHTML = `<svg viewBox="0 0 ${cells.length * 21 + 4} 34" aria-hidden="true"><g transform="skewX(-6) translate(4 1)">` + cells.map((x, i) => `<g transform="translate(${i * 21} 0)">` + seg.map((d, k) => `<path d="${d}" fill="${(S[x.c] || 0) >> k & 1 ? "#ff282c" : "#2c0a0c"}"/>`).join("") + `<circle cx="19" cy="29" r="1.6" fill="${x.dot ? "#ff282c" : "transparent"}"/></g>`).join("") + "</g></svg>";
}
