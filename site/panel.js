/* the panel's parts: the LED window, two knobs with their orange arcs, the pads. SPDX-License-Identifier: MPL-2.0 */
function leds(el, text) {           /* seven segments a digit, the dark ones just visible; four digits */
  const S = { 0: 63, 1: 6, 2: 91, 3: 79, 4: 102, 5: 109, 6: 125, 7: 7, 8: 127, 9: 111, "-": 64, P: 115, A: 119, O: 63, F: 113, E: 121, r: 80, d: 94, n: 84, o: 92, " ": 0 };
  const seg = ["M3 2H15L13 4.4H5Z", "M16 3V14.4L14.7 15.6 13.6 14.4V5.2Z", "M16 17.6V29L13.6 26.8V17.6L14.7 16.4Z", "M3 30H15L13 27.6H5Z", "M2 17.6 3.3 16.4 4.4 17.6V26.8L2 29Z", "M2 3 4.4 5.2V14.4L3.3 15.6 2 14.4Z", "M4 16 5.2 14.8H12.8L14 16 12.8 17.2H5.2Z"];
  const cells = []; for (const c of text) { if (c === "." && cells.length) cells[cells.length - 1].dot = true; else cells.push({ c, dot: false }); } while (cells.length < 4) cells.push({ c: " " });
  el.innerHTML = `<svg viewBox="0 0 ${cells.length * 21 + 4} 34" aria-hidden="true"><g transform="skewX(-6) translate(4 1)">` + cells.map((x, i) => `<g transform="translate(${i * 21} 0)">` + seg.map((d, k) => { const on = (S[x.c] || 0) >> k & 1; return `<path d="${d}" fill="${on ? "#ff3034" : "#2c0a0c"}"${on ? ' style="filter:drop-shadow(0 0 1.1px #ff282c)"' : ""}/>`; }).join("") + `<circle cx="19" cy="29" r="1.7" fill="${x.dot ? "#ff3034" : "transparent"}"/></g>`).join("") + "</g></svg>";
}
function knobs(cv, img) {           /* CUTOFF and RESONANCE as the app draws them: arc, ticks, the rendered knob, its pointer; returns set(a, b), 0 to 1 */
  const K = new Image(), Q = new Image(); let v = [0, 0], ready = 0;
  const draw = () => {
    const w = cv.clientWidth, d = Math.min(3, devicePixelRatio || 1); if (!w) return; cv.width = w * d; cv.height = w * 132 / 300 * d; const g = cv.getContext("2d"), s = w * d / 300; g.setTransform(s, 0, 0, s, 0, 0);
    [["CUTOFF", 78], ["RESONANCE", 222]].forEach(([t, x], i) => {
      const y = 59, r = 32, ro = r * 1.36, th = r * .19, a0 = Math.PI * .75, a = v[i]; g.lineWidth = th; g.strokeStyle = "#a6b0c0"; g.beginPath(); g.arc(x, y, ro, a0, a0 + Math.PI * 1.5); g.stroke();
      if (a > 0) { g.strokeStyle = "#eda63c"; g.beginPath(); g.arc(x, y, ro, a0, a0 + Math.PI * 1.5 * a); g.stroke(); }
      g.strokeStyle = "rgba(20,25,31,.7)"; g.lineWidth = 1.2; for (let k = 0; k <= 10; k++) { const an = a0 + Math.PI * .15 * k; g.beginPath(); g.moveTo(x + Math.cos(an) * (ro - th * .5), y + Math.sin(an) * (ro - th * .5)); g.lineTo(x + Math.cos(an) * (ro + th * .62), y + Math.sin(an) * (ro + th * .62)); g.stroke(); }
      if (ready === 2) { const rot = -135 + 270 * a, k = r / 20, z = K.height / 3, f = -rot / 22.5, n = Math.floor((f - Math.floor(f)) * 12); g.drawImage(K, n % 4 * z, (n >> 2) * z, z, z, x - 32 * k, y - 32 * k, 64 * k, 64 * k); g.save(); g.translate(x, y); g.rotate(rot * Math.PI / 180); g.drawImage(Q, -9 * k, -32 * k, 18 * k, 34 * k); g.restore(); }
      g.fillStyle = "#12171d"; g.font = "700 14px BarlowSC, Arial Narrow, Arial, sans-serif"; g.textAlign = "center"; g.fillText(t, x, 124);
    });
  };
  K.onload = Q.onload = () => { ready++; draw(); }; K.src = img + "knob.webp"; Q.src = img + "pointer.webp"; addEventListener("resize", draw); document.fonts && document.fonts.ready.then(draw);
  return (a, b) => { a = Math.round(a * 500) / 500; b = Math.round(b * 500) / 500; if (a !== v[0] || b !== v[1]) { v = [a, b]; draw(); } };
}
function steps(el) { el.innerHTML = Array(4).fill("<div>" + '<i class="pad"></i>'.repeat(4) + "</div>").join(""); const k = [...el.querySelectorAll("i")]; return (n, now = -1) => k.forEach((e, i) => { e.className = "pad" + (i === now ? " now" : i < n ? " on" : ""); }); }
