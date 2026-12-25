// SPDX-License-Identifier: GPL-3.0-only
// Another car in the editor (inlined into EDITOR.html by editor.py). It takes the pictures of a car seen from above,
// puts them in the frame the app uses (1344 x 756, nose to the left, driver's side at the bottom), prepares the open
// doors and the lights, shows them behind the values and hands the result to layout.json as "car".
// Doors and lights come either from pictures (compared with the shut, unlit one) or are drawn from a few points.
const Car = (() => {
  const VIEW = __CARVIEW__;       // {scale, left, splitScale, splitWidth, tireOut}
  const F10_LHD = __F10CAR__;     // the built-in LHD F10
  const F10_RHD = __F10CAR_RHD__; // the built-in UK RHD F10 (mirrored: the nose points to the right)
  const rightHand = () => !!$("driveSide") && $("driveSide").value === "rhd";
  const activeF10 = () => rightHand() ? F10_RHD : F10_LHD;
  const W = 1344, H = 756, MEMORY = "f10-dashboard-car-v1";
  const SLOTS = [["off", "Doors shut, lights off", "needed"], ["lit", "The same, head and tail lights on", ""],
    ["0", "Only the front door on the bottom side open (left-hand drive: the driver's)", ""], ["1", "Only the front door on the top side open (right-hand drive: the driver's)", ""],
    ["2", "Only the rear door on the bottom side open", ""], ["3", "Only the rear door on the top side open", ""]];
  const WHEELS = ["wheel FL", "wheel FR", "wheel RL", "wheel RR"];
  const DOORS = ["door front-bottom", "door front-top", "door rear-bottom", "door rear-top"];
  // default places, as parts of the car's outline: they fit a saloon and are moved in "adjust points"
  const AT = {tyres: [[.17, .87], [.17, .16], [.80, .88], [.80, .16]], cabin: [.53, .47],
    doors: [[[.30, .91], [.54, .92]], [[.30, .09], [.54, .08]], [[.545, .92], [.73, .91]], [[.545, .08], [.73, .09]]],
    lamps: [[.035, .80], [.035, .20], [.965, .80], [.965, .20]]};
  let car = null;                 // the other car, or null for the built-in one
  let work = Promise.resolve();   // one preparation at a time
  const loaded = new Map();

  const canvas = (w = W, h = H) => { const c = document.createElement("canvas"); c.width = w; c.height = h; return c; };
  const context = c => c.getContext("2d", {willReadFrequently: true});
  const encode = c => c.toDataURL("image/webp", 0.92);   // a browser without WebP gives PNG, which is read too
  function picture(url) {
    if (!loaded.has(url)) {
      const image = new Image(); image.src = url;
      loaded.set(url, image.decode().then(() => image));
      if (loaded.size > 24) loaded.delete(loaded.keys().next().value);
    }
    return loaded.get(url);
  }

  // ---- reading a picture file
  async function fromFile(file) {
    const url = URL.createObjectURL(file);
    try {
      const image = new Image(); image.src = url;
      await image.decode();
      if (image.naturalWidth > 8000 || image.naturalHeight > 8000) throw new Error("The picture is larger than 8000 pixels.");
      const c = canvas(image.naturalWidth, image.naturalHeight);
      context(c).drawImage(image, 0, 0);
      return clearGround(c);
    } finally { URL.revokeObjectURL(url); }
  }
  // a picture with a transparent ground stays as it is; on a black ground the black becomes transparent
  function clearGround(c) {
    const x = context(c), data = x.getImageData(0, 0, c.width, c.height), p = data.data;
    let clear = 0;
    for (let i = 3; i < p.length; i += 4) if (p[i] < 128) clear++;
    if (clear > p.length / 4 * 0.05) return c;
    let bright = 0, border = 0;
    for (let y = 0; y < c.height; y++)
      for (let px = 0; px < c.width; px += (y === 0 || y === c.height - 1) ? 1 : c.width - 1) {
        const i = (y * c.width + px) * 4; border++;
        if (Math.max(p[i], p[i + 1], p[i + 2]) > 40) bright++;
      }
    if (bright > border * 0.2) throw new Error("The background must be transparent or black.");
    for (let i = 0; i < p.length; i += 4) {
      const m = Math.max(p[i], p[i + 1], p[i + 2]);
      if (m < 14) p[i + 3] = 0;
      else { p[i] = p[i] * 255 / m; p[i + 1] = p[i + 1] * 255 / m; p[i + 2] = p[i + 2] * 255 / m; p[i + 3] = m; }
    }
    x.putImageData(data, 0, 0);
    return c;
  }
  // the box of what can be seen; single stray pixels do not count
  function outline(c) {
    const p = context(c).getImageData(0, 0, c.width, c.height).data, cols = new Uint32Array(c.width), rows = new Uint32Array(c.height);
    for (let y = 0; y < c.height; y++)
      for (let x = 0; x < c.width; x++) if (p[(y * c.width + x) * 4 + 3] > 60) { cols[x]++; rows[y]++; }
    const ends = a => { const first = a.findIndex(n => n >= 3); let last = a.length - 1; while (last > first && a[last] < 3) last--; return [first, last + 1]; };
    const [x0, x1] = ends(cols), [y0, y1] = ends(rows);
    return x0 < 0 || y0 < 0 ? null : [x0, y0, x1, y1];
  }
  // how the shut picture has to be scaled and moved so that the car lies where the app expects it
  function frameOf(c) {
    const b = outline(c);
    if (!b) throw new Error("The picture looks empty.");
    const w = b[2] - b[0], h = b[3] - b[1];
    if (w < 1.55 * h) throw new Error("The car must be seen from above and lie across the picture, nose to the left.");
    const s = Math.min(1305 / w, 597 / h);
    return {w: c.width, h: c.height, s: s, dx: 672.5 - (b[0] + w / 2) * s, dy: 369.5 - (b[1] + h / 2) * s};
  }
  function framed(c, t) {   // every picture of a car gets the same transform as the shut one
    const out = canvas(), x = context(out);
    x.imageSmoothingQuality = "high";
    x.drawImage(c, t.dx, t.dy, t.w * t.s, t.h * t.s);
    return out;
  }

  // ---- lining a second picture up with the shut one (generated pictures are often a few pixels off)
  function grey(source, w, h) {
    const c = canvas(w, h), x = context(c);
    x.fillStyle = "#000"; x.fillRect(0, 0, w, h); x.drawImage(source, 0, 0, w, h);
    const p = x.getImageData(0, 0, w, h).data, out = new Int16Array(w * h);
    for (let i = 0; i < out.length; i++) out[i] = (p[4 * i] * 299 + p[4 * i + 1] * 587 + p[4 * i + 2] * 114) / 1000;
    return out;
  }
  function moved(source, k, dx, dy) {
    const out = canvas(), x = context(out);
    x.imageSmoothingQuality = "high";
    x.translate(W / 2 + dx, H / 2 + dy); x.scale(k, k); x.drawImage(source, -W / 2, -H / 2);
    return out;
  }
  function mismatch(a, b, w, h, ox, oy) {   // a big difference counts no more than 40: an open door must not decide
    let sum = 0;
    for (let y = 12; y < h - 12; y++)
      for (let x = 12; x < w - 12; x++) sum += Math.min(40, Math.abs(a[y * w + x] - b[(y - oy) * w + x - ox]));
    return sum;
  }
  function lineUp(shut, other) {
    let a = grey(shut, W / 4, H / 4), best = null, still = 0;
    for (const k of [1, 0.98, 0.99, 1.01, 1.02]) {
      const b = grey(moved(other, k, 0, 0), W / 4, H / 4);
      for (let oy = -8; oy <= 8; oy++)
        for (let ox = -8; ox <= 8; ox++) {
          const cost = mismatch(a, b, W / 4, H / 4, ox, oy);
          if (k === 1 && !ox && !oy) still = cost;
          if (!best || cost < best.cost) best = {cost, k, ox, oy};
        }
    }
    if (best.cost > still * 0.97) return {canvas: other, shift: 0};
    a = grey(shut, W / 2, H / 2);
    const b = grey(moved(other, best.k, 0, 0), W / 2, H / 2);
    let fine = null;
    for (let oy = 2 * best.oy - 2; oy <= 2 * best.oy + 2; oy++)
      for (let ox = 2 * best.ox - 2; ox <= 2 * best.ox + 2; ox++) {
        const cost = mismatch(a, b, W / 2, H / 2, Math.max(-11, Math.min(11, ox)), Math.max(-11, Math.min(11, oy)));
        if (!fine || cost < fine.cost) fine = {cost, ox, oy};
      }
    return {canvas: moved(other, best.k, 2 * fine.ox, 2 * fine.oy), shift: Math.round(Math.hypot(2 * fine.ox, 2 * fine.oy))};
  }

  // ---- an open door from a picture: what it changes in the shut car
  function spread(mask, r) {   // every set pixel grows by r pixels
    const along = (from, step, lines, length, stride) => {
      const out = new Uint8Array(from.length);
      for (let l = 0; l < lines; l++)
        for (let i = 0; i < length; i++) {
          let m = 0;
          for (let j = Math.max(0, i - r); j <= Math.min(length - 1, i + r); j++) { const v = from[l * stride + j * step]; if (v > m) m = v; }
          out[l * stride + i * step] = m;
        }
      return out;
    };
    return along(along(mask, 1, H, W, W), W, W, H, 1);
  }
  function soften(mask) {
    const along = (from, step, lines, length, stride) => {
      const out = new Uint8Array(from.length);
      for (let l = 0; l < lines; l++)
        for (let i = 0; i < length; i++) {
          let sum = 0, n = 0;
          for (let j = Math.max(0, i - 2); j <= Math.min(length - 1, i + 2); j++) { sum += from[l * stride + j * step]; n++; }
          out[l * stride + i * step] = sum / n;
        }
      return out;
    };
    return along(along(mask, 1, H, W, W), W, W, H, 1);
  }
  function doorFromPicture(shut, open, i, box, ends) {
    const a = grey(shut, W, H), b = grey(open, W, H), gone = new Uint8Array(W * H), either = new Uint8Array(W * H);
    const bw = box[2] - box[0], bh = box[3] - box[1], middle = box[1] + bh / 2, bottom = i % 2 === 0;
    const x0 = Math.max(0, Math.round(ends[0][0] - 0.05 * bw)), x1 = Math.min(W, Math.round(ends[1][0] + 0.12 * bw));
    const y0 = bottom ? Math.round(middle + 0.08 * bh) : 0, y1 = bottom ? H : Math.round(middle - 0.08 * bh);
    const inside = (x, y) => x >= x0 && x < x1 && y >= y0 && y < y1;
    for (let y = y0; y < y1; y++)
      for (let x = x0; x < x1; x++) {
        const k = y * W + x;
        if (a[k] - b[k] >= 40) gone[k] = 255;
        if (gone[k] || b[k] - a[k] >= 40) either[k] = 255;
      }
    const near = spread(either, 7), patch = spread(gone, 1);
    for (let k = 0; k < near.length; k++) if (!inside(k % W, (k / W) | 0)) near[k] = patch[k] = 0;
    const soft = soften(near);
    const out = canvas(), ox = context(out), cover = ox.createImageData(W, H);
    for (let k = 0; k < patch.length; k++) cover.data.set([7, 9, 12, patch[k] * 0.9], 4 * k);   // the shut door goes away
    ox.putImageData(cover, 0, 0);
    const lines = canvas(), lx = context(lines);
    lx.drawImage(open, 0, 0);
    const data = lx.getImageData(0, 0, W, H);
    for (let k = 0; k < soft.length; k++) data.data[4 * k + 3] = data.data[4 * k + 3] * soft[k] / 255;
    lx.putImageData(data, 0, 0);
    ox.drawImage(lines, 0, 0);
    return out;
  }

  // ---- an open door without a picture: the strip of the body between hinge and end, turned around the hinge
  function doorDrawn(shut, i, box, ends, angle) {
    const [h, e] = ends, bh = box[3] - box[1], vx = e[0] - h[0], vy = e[1] - h[1], length = Math.hypot(vx, vy) || 1;
    let nx = -vy / length, ny = vx / length;   // across the door, to the outside of the car
    if ((i % 2 === 0) !== (ny > 0)) { nx = -nx; ny = -ny; }
    const out_ = 0.035 * bh, in_ = 0.13 * bh, at = (p, d) => [p[0] + nx * d, p[1] + ny * d];
    const corners = [at(h, out_), at(e, out_), at(e, -in_), at(h, -in_)];
    const out = canvas(), x = context(out);
    const path = () => { x.beginPath(); corners.forEach((p, k) => k ? x.lineTo(p[0], p[1]) : x.moveTo(p[0], p[1])); x.closePath(); };
    path(); x.fillStyle = "rgba(7,9,12,0.86)"; x.fill();
    const turn = (-vy * nx + vx * ny) >= 0 ? 1 : -1;
    x.translate(h[0], h[1]); x.rotate(turn * angle * Math.PI / 180); x.translate(-h[0], -h[1]);
    x.save(); path(); x.clip(); x.fillStyle = "rgba(7,9,12,0.7)"; x.fill(); x.drawImage(shut, 0, 0); x.restore();
    path(); x.lineWidth = 2.5; x.strokeStyle = "rgba(230,236,244,0.9)"; x.stroke();
    x.beginPath(); x.moveTo(...corners[0]); x.lineTo(...corners[1]);
    x.shadowColor = "#e7222e"; x.shadowBlur = 16; x.lineWidth = 5; x.strokeStyle = "rgba(231,34,46,0.95)"; x.stroke();
    return out;
  }
  // ---- lights without a picture: beams at the head lamps, red glow at the tail lamps
  function litDrawn(shut, box, lamps) {
    const bw = box[2] - box[0], bh = box[3] - box[1], out = canvas(), x = context(out);
    x.drawImage(shut, 0, 0);
    x.globalCompositeOperation = "lighter";
    const glow = (cx, cy, rx, ry, rgb, a) => {
      x.save(); x.translate(cx, cy); x.scale(rx, ry);
      const g = x.createRadialGradient(0, 0, 0, 0, 0, 1);
      g.addColorStop(0, "rgba(" + rgb + "," + a + ")"); g.addColorStop(0.5, "rgba(" + rgb + "," + a * 0.45 + ")"); g.addColorStop(1, "rgba(" + rgb + ",0)");
      x.fillStyle = g; x.fillRect(-1, -1, 2, 2); x.restore();
    };
    for (const p of lamps.slice(0, 2)) { glow(p[0] - 0.08 * bw, p[1], 0.11 * bw, 0.10 * bh, "170,205,255", 0.85); glow(p[0], p[1], 0.022 * bw, 0.045 * bh, "255,255,255", 0.95); }
    for (const p of lamps.slice(2)) { glow(p[0] + 0.025 * bw, p[1], 0.055 * bw, 0.10 * bh, "255,25,30", 0.9); glow(p[0], p[1], 0.016 * bw, 0.045 * bh, "255,90,80", 0.95); }
    return out;
  }

  // ---- what follows from the pictures and the points
  async function prepare(c, what) {
    const shut = await picture(c.off), e = c.edit;
    if (what !== "doors") c.lit = e.lit || encode(litDrawn(shut, c.box, e.lamps));
    if (what !== "lit")
      for (let i = 0; i < 4; i++)
        c.doors[i] = encode(e.open[i] ? doorFromPicture(shut, await picture(e.open[i]), i, c.box, e.doors[i])
                                      : doorDrawn(shut, i, c.box, e.doors[i], e.angle));
  }
  async function newCar(source, name) {
    const t = frameOf(source), shut = framed(source, t), box = outline(shut);
    const at = ([fx, fy]) => [Math.round(box[0] + fx * (box[2] - box[0])), Math.round(box[1] + fy * (box[3] - box[1]))];
    const c = {version: 1, name: name, box: box, off: encode(shut), lit: null, doors: [null, null, null, null],
      tyres: AT.tyres.map(at), cabin: at(AT.cabin),
      edit: {transform: t, lit: null, open: [null, null, null, null], doors: AT.doors.map(d => d.map(at)), lamps: AT.lamps.map(at), angle: +$("doorAngle").value}};
    await prepare(c);
    return c;
  }
  const usable = c => !!(c && c.version === 1 && typeof c.off === "string" && c.off.startsWith("data:image/") &&
    Array.isArray(c.box) && c.box.length === 4 && Array.isArray(c.doors) && Array.isArray(c.tyres) && c.tyres.length === 4 &&
    Array.isArray(c.cabin) && c.edit && Array.isArray(c.edit.open) && Array.isArray(c.edit.doors) && Array.isArray(c.edit.lamps));

  // ---- the picture behind the values
  function place(forSplit) {   // as layout.py places the car: page = offset + frame * s
    const c = car || activeF10(), [x0, y0, x1, y1] = c.box;
    const sc = forSplit ? VIEW.splitScale : VIEW.scale;
    const w = Math.floor((x1 - x0) * sc), h = Math.floor((y1 - y0) * sc);
    const s = w / (x1 - x0), left = forSplit ? Math.floor((VIEW.splitWidth - w) / 2) : c.left || VIEW.left, top = Math.floor((374 - h) / 2);
    return {s: s, ox: left - x0 * s, oy: top - y0 * s, boxLeft: left};
  }
  async function paint() {
    const doors = $("seeDoors").checked, lit = $("seeLights").checked;
    const rhd = $("driveSide") && $("driveSide").value === "rhd", split = $("seeSplit") && $("seeSplit").checked;
    const c = car || activeF10(), pw = split ? VIEW.splitWidth : 1024;
    if (!car && !doors && !lit && !rhd && !split) { stage.style.backgroundImage = ""; return; }   // the built-in picture of the style sheet
    const {s, ox, oy} = place(split), out = canvas(pw, 374), x = context(out);
    x.fillStyle = "#07090c"; x.fillRect(0, 0, pw, 374);
    x.imageSmoothingQuality = "high";
    for (const url of [lit ? c.lit : c.off].concat(doors ? c.doors : []))
      if (url) x.drawImage(await picture(url), ox, oy, W * s, H * s);
    stage.style.backgroundImage = "url(" + out.toDataURL("image/png") + ")";
  }

  // ---- the points the user can move
  function points() {
    if (!car) return [];
    const list = car.tyres.map((p, i) => ({p, label: WHEELS[i], kind: "wheel"}));
    list.push({p: car.cabin, label: "cabin", kind: "wheel"});
    car.edit.doors.forEach((d, i) => { list.push({p: d[0], label: DOORS[i] + " hinge", kind: "door", what: "doors"}); list.push({p: d[1], label: DOORS[i] + " end", kind: "door", what: "doors"}); });
    car.edit.lamps.forEach((p, i) => list.push({p, label: i < 2 ? "head lamp" : "tail lamp", kind: "lamp", what: "lit"}));
    return list;
  }
  function marks() {
    for (const m of stage.querySelectorAll(".mark, .markLines")) m.remove();
    if (!car || !$("carPoints").checked) return;
    const {s, ox, oy} = place();
    const svg = document.createElementNS("http://www.w3.org/2000/svg", "svg");
    svg.setAttribute("class", "markLines"); svg.setAttribute("viewBox", "0 0 1024 374");
    for (const [h, e] of car.edit.doors) {
      const line = document.createElementNS(svg.namespaceURI, "line");
      for (const [k, v] of [["x1", ox + h[0] * s], ["y1", oy + h[1] * s], ["x2", ox + e[0] * s], ["y2", oy + e[1] * s]]) line.setAttribute(k, v);
      svg.appendChild(line);
    }
    stage.appendChild(svg);
    for (const item of points()) {
      const m = document.createElement("div");
      m.className = "mark " + item.kind; m.title = item.label;
      m.style.left = ox + item.p[0] * s + "px"; m.style.top = oy + item.p[1] * s + "px";
      let held = false;
      m.addEventListener("pointerdown", ev => { ev.stopPropagation(); ev.preventDefault(); held = true; m.setPointerCapture(ev.pointerId); });
      m.addEventListener("pointermove", ev => {
        if (!held) return;
        ev.stopPropagation();
        const p = pagePoint(ev);
        item.p[0] = Math.round(clamp((p.x - ox) / s, 0, W)); item.p[1] = Math.round(clamp((p.y - oy) / s, 0, H));
        m.style.left = ox + item.p[0] * s + "px"; m.style.top = oy + item.p[1] * s + "px";
        $("info").textContent = item.label;
      });
      m.addEventListener("pointerup", ev => {
        if (!held) return;
        ev.stopPropagation(); held = false;
        run(async () => { if (item.what) await prepare(car, item.what); });
      });
      stage.appendChild(m);
    }
  }

  // ---- the panel
  function remember() {
    try { localStorage.setItem(MEMORY, JSON.stringify({car})); }
    catch (e) { localStorage.removeItem(MEMORY); say("The car does not fit in the browser's memory: press Save before closing the page."); }
  }
  function show() {
    const rhd = $("driveSide") && $("driveSide").value === "rhd";
    $("carName").textContent = car ? car.name : (rhd ? "BMW F10 (UK RHD, built in)" : "BMW F10 (built in)");
    $("carBack").classList.toggle("hidden", !car);
    $("carTools").classList.toggle("hidden", !car);
    for (const [key] of SLOTS) {
      const has = !!car && (key === "off" || (key === "lit" ? !!car.edit.lit : !!car.edit.open[+key]));
      $("carState" + key).textContent = has ? "picture" : !car ? "" : "drawn for you";
      $("carDrop" + key).classList.toggle("hidden", !has || key === "off");
      $("carFile" + key).disabled = key !== "off" && !car;
    }
    if (car) { $("doorAngle").value = car.edit.angle; $("doorAngleV").textContent = car.edit.angle + "°"; }
  }
  function run(change) {   // one change after the other, then the picture, the points and the memory
    work = work.then(async () => {
      $("carBusy").textContent = "preparing the pictures...";
      await new Promise(r => setTimeout(r, 30));
      try { await change(); remember(); }
      catch (e) { say(e && e.message ? e.message : "This picture cannot be used."); }
      $("carBusy").textContent = "";
      show(); await paint(); marks();
    });
    return work;
  }
  async function take(key, file) {
    const source = await fromFile(file);
    if (key === "off") {
      const first = !car;
      car = await newCar(source, file.name.replace(/\.[^.]+$/, "").slice(0, 40));
      if (first && rightHand()) mirrorPage();   // your own car always has its nose to the left
      say("Now check the points (wheels, doors, lamps).");
      return;
    }
    const shut = await picture(car.off), line = lineUp(shut, framed(source, car.edit.transform)), url = encode(line.canvas);
    if (key === "lit") { car.edit.lit = url; await prepare(car, "lit"); }
    else { car.edit.open[+key] = url; await prepare(car, "doors"); }
    say("Added" + (line.shift ? " (moved " + line.shift + " px to line it up)." : "."));
  }

  function build() {
    const table = $("carSlots");
    for (const [key, label, need] of SLOTS) {
      const row = document.createElement("tr");
      row.innerHTML = "<td></td><td><input type=file accept='image/png,image/webp,image/jpeg'></td><td></td><td><button class=hidden>Remove</button></td>";
      row.children[0].textContent = label + (need ? " (" + need + ")" : "");
      const input = row.querySelector("input"), drop = row.querySelector("button");
      input.id = "carFile" + key; row.children[2].id = "carState" + key; drop.id = "carDrop" + key;
      input.onchange = () => { const file = input.files[0]; input.value = ""; if (file) run(() => take(key, file)); };
      drop.onclick = () => run(async () => {
        if (key === "lit") { car.edit.lit = null; await prepare(car, "lit"); }
        else { car.edit.open[+key] = null; await prepare(car, "doors"); }
      });
      table.appendChild(row);
    }
    $("carOpen").onclick = () => $("carPanel").classList.toggle("hidden");
    $("carBack").onclick = () => run(async () => { car = null; if (rightHand()) mirrorPage(); });
    $("seeDoors").onchange = $("seeLights").onchange = () => run(async () => {});
    $("carPoints").onchange = () => {
      if ($("carPoints").checked) $("seeDoors").checked = $("seeLights").checked = true;
      run(async () => {});
    };
    $("doorAngle").oninput = () => { $("doorAngleV").textContent = $("doorAngle").value + "°"; };
    $("doorAngle").onchange = () => { $("seeDoors").checked = true; run(async () => { car.edit.angle = +$("doorAngle").value; await prepare(car, "doors"); }); };
  }

  return {
    // at the start: what the browser remembers beats what was built into the page
    start(initial) {
      build();
      try { const mine = JSON.parse(localStorage.getItem(MEMORY)); if (mine && "car" in mine) initial = mine.car; } catch (e) {}
      car = usable(initial) ? initial : null;
      return run(async () => {});
    },
    load: other => run(async () => { car = usable(other) ? other : null; }),   // a layout file brings its car
    repaint: () => run(async () => {}),
    splitAnchor(metric, fx, fy, w, h) {
      const c = car || activeF10(), fullP = place(false), splitP = place(true);
      const map = {cabin_temp: [c.cabin, 0]};
      ["tire_fl", "tire_fr", "tire_rl", "tire_rr"].forEach((wheel, i) => {   // the wheels at the bottom: down, the others up
        const down = c.tyres[i][1] > c.tyres[i ^ 1][1];
        map[wheel] = map[wheel + "_psi"] = [c.tyres[i], VIEW.tireOut[down ? 0 : 1]];
      });
      if (metric && map[metric]) {
        const [pt, dy] = map[metric], px = splitP.ox + pt[0] * splitP.s, py = splitP.oy + pt[1] * splitP.s;
        return {x: Math.round(clamp(px - w / 2, 0, VIEW.splitWidth - w)), y: Math.round(clamp(py - h / 2 + dy, 0, 374 - h)), follows: true};
      }
      const sx = Math.round(splitP.boxLeft + (fx - fullP.boxLeft) * (VIEW.splitScale / VIEW.scale));
      return {x: Math.round(clamp(sx, 0, Math.max(0, VIEW.splitWidth - w))), y: Math.round(clamp(fy, 0, Math.max(0, 374 - h))), follows: false};
    },
    mirror: VIEW.mirror, splitWidth: VIEW.splitWidth,
    data: () => car,
    idle: () => work,
  };
})();
