// src/lib/motion-core/image-compare.mjs
import { createSurface } from "./motion-runtime";
var WIDTH = 270;
var HEIGHT = 360;
var clamp = (value, min, max) => Math.min(max, Math.max(min, value));
function createImageCompare(host, initial, css, defaultImage) {
  const scope = createSurface(host, {
    css,
    width: WIDTH,
    height: HEIGHT,
    markup: `<div class="cmp-scene"><div class="cmp" role="slider" tabindex="0" aria-label="Image compare" aria-valuemin="0" aria-valuemax="100">
      <img class="cmp-img cmp-after" alt="" draggable="false" />
      <div class="cmp-before"><img class="cmp-img" alt="" draggable="false" /></div>
      <span class="cmp-tag">Before</span><span class="cmp-tag cmp-right">After</span>
      <svg class="cmp-line" width="270" height="360" viewBox="0 0 270 360" aria-hidden="true"><path /></svg>
      <span class="cmp-grip"><span class="cmp-knob"><svg width="16" height="10" viewBox="0 0 16 10" aria-hidden="true"><path d="M5 1 1 5l4 4M11 1l4 4-4 4" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round" /></svg></span></span>
    </div></div>`
  }, initial);
  const { root, on, reduced, requestAnimationFrame, cancelAnimationFrame } = scope;
  const slider = root.querySelector(".cmp");
  const after = root.querySelector(".cmp-after");
  const before = root.querySelector(".cmp-before");
  const beforeImage = before.querySelector("img");
  const [leftTag, rightTag] = root.querySelectorAll(".cmp-tag");
  const path = root.querySelector(".cmp-line path");
  const grip = root.querySelector(".cmp-grip");
  const doc = host.ownerDocument;
  const browser = doc.defaultView;
  let options = { labels: true, corner: 20, ...initial };
  let position = 0.5;
  let destination = null;
  let ends = 0.5;
  let velocity = 0;
  let previousTime = 0;
  let frame = 0;
  let drag;
  let destroyed = false;
  function paint() {
    const x = position * WIDTH;
    const bend = clamp((position - ends) * WIDTH * 0.5, -9, 9);
    const top = (x - bend).toFixed(2);
    const segment = `Q ${(x + bend).toFixed(2)} ${HEIGHT / 2} ${top} ${HEIGHT}`;
    path.setAttribute("d", `M ${top} 0 ${segment}`);
    before.style.clipPath = `path("M 0 0 L ${top} 0 ${segment} L 0 ${HEIGHT} Z")`;
    grip.style.left = `${x}px`;
    leftTag.style.opacity = clamp((position - 0.14) * 4, 0, 1);
    rightTag.style.opacity = clamp((0.86 - position) * 4, 0, 1);
    const percentage = String(Math.round(position * 100));
    if (slider.getAttribute("aria-valuenow") !== percentage) slider.setAttribute("aria-valuenow", percentage);
  }
  function settle() {
    if (frame) cancelAnimationFrame(frame);
    frame = 0;
    position = destination ?? position;
    destination = null;
    ends = position;
    velocity = 0;
    paint();
  }
  function step(time) {
    frame = 0;
    const dt = Math.min(0.033, Math.max(0, (time - previousTime) / 1e3));
    previousTime = time;
    if (destination !== null) {
      position += (destination - position) * (1 - Math.pow(4e-4, dt));
      if (Math.abs(destination - position) < 5e-4) {
        position = destination;
        destination = null;
      }
    }
    velocity += ((position - ends) * 620 - velocity * 44) * dt;
    ends += velocity * dt;
    if (destination === null && Math.abs(position - ends) < 6e-4 && Math.abs(velocity) < 2e-3) {
      settle();
      return;
    }
    paint();
    frame = requestAnimationFrame(step);
  }
  function wake() {
    if (reduced() || doc.hidden) {
      settle();
      return;
    }
    if (frame) return;
    previousTime = browser.performance.now();
    frame = requestAnimationFrame(step);
  }
  function glide(to) {
    destination = to;
    wake();
  }
  function at(clientX) {
    const box = slider.getBoundingClientRect();
    return clamp((clientX - box.left) / box.width, 0, 1);
  }
  function endDrag() {
    if (!drag) return;
    const { pointerId } = drag;
    drag = void 0;
    slider.removeAttribute("data-held");
    if (slider.hasPointerCapture(pointerId)) slider.releasePointerCapture(pointerId);
  }
  on(slider, "pointerdown", (event) => {
    if (event.button !== 0 || drag) return;
    const value = at(event.clientX);
    drag = { pointerId: event.pointerId, speed: 0, time: browser.performance.now(), last: value };
    slider.setPointerCapture(event.pointerId);
    slider.setAttribute("data-held", "");
    glide(value);
  });
  on(slider, "pointermove", (event) => {
    if (drag?.pointerId !== event.pointerId) return;
    const value = at(event.clientX);
    const now = browser.performance.now();
    drag.speed = (value - drag.last) / Math.max(1, now - drag.time);
    drag.last = value;
    drag.time = now;
    destination = null;
    position = value;
    paint();
    wake();
  });
  on(slider, "pointerup", (event) => {
    if (drag?.pointerId !== event.pointerId) return;
    const { speed, time } = drag;
    endDrag();
    if (browser.performance.now() - time <= 80 && Math.abs(speed) > 25e-4) glide(speed > 0 ? 1 : 0);
  });
  for (const eventName of ["pointercancel", "lostpointercapture"]) {
    on(slider, eventName, (event) => {
      if (drag?.pointerId === event.pointerId) endDrag();
    });
  }
  on(slider, "keydown", (event) => {
    const value = destination ?? position;
    let next;
    switch (event.key) {
      case "ArrowLeft":
      case "ArrowDown":
        next = value - 0.1;
        break;
      case "ArrowRight":
      case "ArrowUp":
        next = value + 0.1;
        break;
      case "Home":
        next = 0;
        break;
      case "End":
        next = 1;
        break;
      default:
        return;
    }
    event.preventDefault();
    glide(clamp(next, 0, 1));
  });
  on(browser.matchMedia("(prefers-reduced-motion: reduce)"), "change", () => {
    if (reduced()) settle();
  });
  on(doc, "visibilitychange", () => {
    if (doc.hidden) {
      endDrag();
      settle();
    }
  });
  function applyOptions() {
    slider.style.borderRadius = `${clamp(Number.isFinite(options.corner) ? options.corner : 20, 0, 28)}px`;
    leftTag.hidden = rightTag.hidden = !options.labels;
    const color = options.afterSrc ?? defaultImage;
    const raw = options.beforeSrc ?? color;
    if (after.getAttribute("src") !== color) after.src = color;
    if (beforeImage.getAttribute("src") !== raw) beforeImage.src = raw;
    beforeImage.toggleAttribute("data-monochrome", options.beforeSrc == null);
  }
  applyOptions();
  paint();
  return {
    ...scope.controller,
    update(next) {
      if (destroyed) return;
      options = { ...options, ...next };
      scope.controller.update(next);
      applyOptions();
      if (reduced()) settle();
    },
    destroy() {
      if (destroyed) return;
      destroyed = true;
      endDrag();
      scope.controller.destroy();
    }
  };
}

// src/lib/motion-core/image-compare-entry.js
/*!
MIT License

Copyright (c) 2026 Lorenzo Cabra

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

*/
function mountImageCompare(target, options = {}) {
  return createImageCompare(target, options, `/* Image compare — adapted from Bencho by Lorenzo Cabra (MIT). */
.cmp-scene {
  display: grid;
  min-height: var(--motion-height, 360px);
  place-items: center;
  background: var(--card);
}

.cmp {
  --ink: var(--foreground, #17181a);
  --fill-on: var(--card-foreground, var(--ink));
  --fill-slab: var(--card, #fff);
  --font-ui: var(--font-site-sans, system-ui, sans-serif);
  --signal: var(--ring, #2231dd);
  position: relative;
  width: 270px;
  height: 360px;
  overflow: hidden;
  touch-action: none;
  cursor: ew-resize;
  outline: none;
  user-select: none;
  -webkit-user-select: none;
  background: var(--muted);
}

.cmp:focus-visible { box-shadow: 0 0 0 2px var(--signal); }

.cmp-img {
  position: absolute;
  inset: 0;
  width: 100%;
  height: 100%;
  object-fit: contain;
  display: block;
  pointer-events: none;
  -webkit-user-drag: none;
}

/* No drift: the two states stay exactly in register. */
.cmp-before { position: absolute; inset: 0; pointer-events: none; background: var(--muted); }
.cmp-before [data-monochrome] { filter: grayscale(1) brightness(.77); }

.cmp-tag {
  position: absolute;
  top: 12px;
  left: 12px;
  padding: 4px 12px;
  border-radius: 999px;
  background: rgba(23, 24, 26, 0.36);
  backdrop-filter: blur(10px);
  color: #fff;
  font: 500 12px/1.45 var(--font-ui);
  pointer-events: none;
}

.cmp-tag.cmp-right { left: auto; right: 12px; }

/* The line is drawn so it can bend: a 2px white curve with a soft glow. */
.cmp-line {
  position: absolute;
  inset: 0;
  overflow: visible;
  pointer-events: none;
  filter: drop-shadow(0 0 6px rgba(255, 255, 255, .5));
}

.cmp-line path { fill: none; stroke: #fff; stroke-width: 2; }
.cmp-grip { position: absolute; top: 0; bottom: 0; width: 0; pointer-events: none; }

.cmp-knob {
  position: absolute;
  left: 50%;
  top: 50%;
  width: 36px;
  height: 36px;
  translate: -50% -50%;
  display: grid;
  place-items: center;
  border-radius: 50%;
  background: var(--fill-slab);
  color: var(--fill-on);
  box-shadow: 0 2px 12px rgba(23, 24, 26, .25);
  transition: scale 220ms cubic-bezier(.24, 1.34, .38, 1);
}

.cmp:hover .cmp-knob { scale: 1.08; }
.cmp[data-held] .cmp-knob { scale: .9; }
`, "");
}
export {
  mountImageCompare
};
