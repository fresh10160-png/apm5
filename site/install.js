/* the top of the page is the FM-1's update screen: the LEDs count, sixteen steps fill, the filter opens; then the light goes to step 2 */
(() => {
  const $ = i => document.getElementById(i), bar = $("bar"), st = $("status"), al = $("alert"), set = steps($("strip")), turn = knobs($("k1"), "../img/"); let was = "", sweep = -1;
  const show = () => {
    const done = /^Done/.test(st.textContent), v = done ? 100 : Math.floor(bar.value), bad = !!al.textContent, busy = v > 0 && !done, wait = !busy && !done && !bad;
    const a = bad ? "STOPPED" : done ? "DONE" : busy ? "UPDATING" : "READY", b = done ? "NOW STEP 2" : busy ? "NEW FIRMWARE" : bad ? "SEE BELOW" : "CONNECT THE FM-1", k = a + b + v;
    const other = done && !/original firmware/.test(st.textContent); $("other").hidden = !other; $("appkey").classList.toggle("on", other); $("go").classList.toggle("on", !done && !$("go").disabled);
    if (k !== was) { was = k; leds($("led"), bad ? " Err" : v > 0 ? String(v).padStart(4) : "----"); $("nm").textContent = a; $("vs").textContent = b; turn(v / 100, .2 + .5 * v / 100); }
    const n = Math.floor(v * 16 / 100); if (wait) sweep = (sweep + 1) % 16; set(n, busy ? n : wait && !matchMedia("(prefers-reduced-motion: reduce)").matches ? sweep : -1);
  };
  show(); setInterval(show, 200);
})();
