/* the LEDs count the install; once it is done the light goes to step 2 */
(() => {
  const bar = document.getElementById("bar"), st = document.getElementById("status"), al = document.getElementById("alert"), el = document.getElementById("led");
  let was = "";
  const show = () => {
    const done = /^Done/.test(st.textContent), v = bar.value, t = al.textContent ? " Err" : done ? "donE" : v > 0 ? String(Math.floor(v)).padStart(4) : "----";
    document.getElementById("appkey").classList.toggle("on", done);
    document.getElementById("go").classList.toggle("on", !done && !document.getElementById("go").disabled);
    if (t !== was) { was = t; leds(el, t); }
  };
  show(); setInterval(show, 250);
})();
