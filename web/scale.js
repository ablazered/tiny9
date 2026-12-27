// Averages game pixels by area, in linear light, onto #smooth at non-whole scales. #screen always holds the unscaled game picture.
"use strict";
const TCScale = (() => {
  const VERTEX = `#version 300 es
void main() { gl_Position = vec4(gl_VertexID == 1 ? 3.0 : -1.0, gl_VertexID == 2 ? 3.0 : -1.0, 0.0, 1.0); }`;
  const FRAGMENT = `#version 300 es
precision highp float; precision highp int; precision highp sampler2D;
uniform sampler2D game;                                     // sRGB: a fetch gives light
uniform ivec2 size;                                         // the picture in physical pixels
out vec4 color;
void main() {
  ivec2 n = textureSize(game, 0), i = ivec2(gl_FragCoord.xy);
  i.y = size.y - 1 - i.y;
  ivec2 a = i * n / size, b = min(a + 1, n - 1);            // the first game pixel under this one and the next, in each direction
  vec2 w = min(vec2((a + 1) * size - i * n) / vec2(n), 1.0);       // the part of this pixel that the first one covers
  vec3 light = mix(mix(texelFetch(game, b, 0).rgb, texelFetch(game, ivec2(a.x, b.y), 0).rgb, w.x), mix(texelFetch(game, ivec2(b.x, a.y), 0).rgb, texelFetch(game, a, 0).rgb, w.x), w.y);
  color = vec4(mix(1.055 * pow(light, vec3(1.0 / 2.4)) - 0.055, light * 12.92, lessThanEqual(light, vec3(0.0031308))), 1.0);
}`;
  const screen = document.getElementById("screen"), smooth = document.getElementById("smooth");
  const gl = smooth.getContext("webgl2", { alpha: false, antialias: false, depth: false, failIfMajorPerformanceCaveat: true });
  let last = null, size = null;                              // size is null while the WebGL context is not ready.
  let boxW = 0, boxH = 0;

  function setup() {
    const program = gl.createProgram();
    for (const [type, text] of [[gl.VERTEX_SHADER, VERTEX], [gl.FRAGMENT_SHADER, FRAGMENT]]) {
      const shader = gl.createShader(type);
      gl.shaderSource(shader, text); gl.compileShader(shader); gl.attachShader(program, shader);
    }
    gl.linkProgram(program);
    if (!gl.getProgramParameter(program, gl.LINK_STATUS)) { console.warn("scale.js: " + gl.getProgramInfoLog(program)); return; }
    gl.useProgram(program);
    gl.bindTexture(gl.TEXTURE_2D, gl.createTexture());
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);
    size = gl.getUniformLocation(program, "size");
  }
  // Software WebGL is slower than no WebGL, and Chromium does not always report software rendering as a performance caveat.
  const software = () => { const names = gl.getExtension("WEBGL_debug_renderer_info"); return /swiftshader|llvmpipe|softpipe|basic render|software/i.test(gl.getParameter(names ? names.UNMASKED_RENDERER_WEBGL : gl.RENDERER)); };
  if (gl && !software()) {
    setup();
    smooth.addEventListener("webglcontextlost", e => { e.preventDefault(); size = null; if (last) show(last); });
    smooth.addEventListener("webglcontextrestored", () => { setup(); if (last) show(last); });
  }

  // Box edges in physical pixels. devicePixelContentBoxSize resolves exact half pixels. Safari lacks this property, and device emulation reports CSS pixels.
  function measure(entry) {
    const r = screen.getBoundingClientRect(), dpr = window.devicePixelRatio || 1, edge = v => Math.round(v * dpr), own = entry?.devicePixelContentBoxSize?.[0];
    boxW = edge(r.right + scrollX) - edge(r.left + scrollX); boxH = edge(r.bottom + scrollY) - edge(r.top + scrollY);
    if (own && Math.abs(own.inlineSize - boxW) < 2 && Math.abs(own.blockSize - boxH) < 2) { boxW = own.inlineSize; boxH = own.blockSize; }
  }
  const watch = new ResizeObserver(([entry]) => { measure(entry); if (last) show(last); });
  try { watch.observe(screen, { box: "device-pixel-content-box" }); } catch { watch.observe(screen); }

  function show(picture) {
    last = picture;
    if (!boxW) measure();
    const W = picture.width, H = picture.height, k = TCDevice.state().k, whole = Math.abs(k - Math.round(k)) * W < 0.5;
    screen.classList.toggle("reduced", k < 1);               // Fewer physical pixels than game pixels: use the browser's own smoothing.
    smooth.hidden = !size || whole || boxW < W || boxH < H;
    if (smooth.hidden) return;
    if (smooth.width !== boxW || smooth.height !== boxH) { smooth.width = boxW; smooth.height = boxH; }
    gl.viewport(0, 0, boxW, boxH);
    gl.uniform2i(size, boxW, boxH);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.SRGB8_ALPHA8, W, H, 0, gl.RGBA, gl.UNSIGNED_BYTE, picture);
    gl.drawArrays(gl.TRIANGLES, 0, 3);
  }
  return { show };
})();
