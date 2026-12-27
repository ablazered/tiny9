// Audio input for the launcher's receive screen: the page supplies 48 kHz mono samples and the engine decodes them.
"use strict";
const TCReceive = (() => {
  const RATE = 48000, MIC_BLOCK = 2400;
  const pace = { budgetMs: 8 };
  const WORKLET = `registerProcessor("rx-capture", class extends AudioWorkletProcessor {
    constructor() { super(); this.buf = new Float32Array(${MIC_BLOCK}); this.n = 0; }
    process(inputs) {
      const ch = inputs[0][0];
      if (ch) for (let i = 0; i < ch.length; i++) {
        this.buf[this.n++] = ch[i];
        if (this.n === this.buf.length) { this.port.postMessage(this.buf.slice()); this.n = 0; }
      }
      return true;
    }
  });`;
  let exp = null, host = null, status = null, file = null, mic = null;

  const t = TCI18n.t, say = (key, bad = false, ...args) => { TCI18n.text(status, () => t(key, ...args)); status.dataset.bad = bad ? "1" : ""; };
  const toInt16 = x => Math.max(-32768, Math.min(32767, Math.round(x * 32767)));

  // Only the launcher has the receive screen, so a running game is left before the screen is requested.
  function begin() {
    if (host.programId() !== "launcher") host.bootShell();
    exp.rx_request();
  }

  function push(block) {
    new Int16Array(exp.memory.buffer, exp.rx_buf(), block.length).set(block);
    return exp.rx_push(block.length) === 1;
  }

  async function decode(blob) {
    const Offline = window.OfflineAudioContext || window.webkitOfflineAudioContext;
    const audio = await new Offline(1, 1, RATE).decodeAudioData(await blob.arrayBuffer());     // resampled to 48 kHz by the browser
    const mono = new Float32Array(audio.length);
    for (let c = 0; c < audio.numberOfChannels; c++) audio.getChannelData(c).forEach((v, i) => { mono[i] += v / audio.numberOfChannels; });
    return Int16Array.from(mono, toInt16);
  }

  async function receiveFile(blob) {
    stopMic();
    let samples;
    try { samples = await decode(blob); }
    catch (e) {
      console.warn("audio decode failed:", e?.message || e);
      say(/\.(ogg|oga|opus)$/i.test(blob.name || "") ? "rx.noogg" : "rx.unreadable", true);
      return;
    }
    begin();
    file = { samples, at: 0, said: 0 };
    say("rx.filelen", false, (samples.length / RATE).toFixed(1));
  }

  function pump() {
    if (!file) return;
    const t0 = performance.now(), chunk = exp.rx_chunk();
    while (performance.now() - t0 < pace.budgetMs) {
      if (!exp.rx_active()) { file = null; return say("rx.canceled"); }
      const block = file.samples.subarray(file.at, file.at + chunk);
      file.at += block.length;
      if (file.at - file.said >= RATE) {
        file.said = file.at;
        say("rx.progress", false, (file.samples.length / RATE).toFixed(1), (file.at / RATE).toFixed(0));
      }
      if (!push(block)) { file = null; return say("rx.filedone"); }
      if (file.at >= file.samples.length) {
        const done = exp.rx_flush() === 1;
        file = null;
        return say(done ? "rx.filedone" : "rx.fileend", !done);
      }
    }
  }

  function resampler(from) {
    let pos = 0, prev = 0;
    const step = from / RATE;
    return block => {
      const out = [];
      for (; Math.floor(pos) + 1 < block.length; pos += step) {
        const k = Math.floor(pos), t = pos - k, a = k < 0 ? prev : block[k];
        out.push(a * (1 - t) + block[k + 1] * t);
      }
      pos -= block.length;
      prev = block[block.length - 1];
      return Float32Array.from(out);
    };
  }

  function stopMic() {
    if (!mic) return;
    mic.stream.getTracks().forEach(t => t.stop());
    mic.ctx.close().catch(() => {});
    mic = null;
  }

  async function startMic() {
    if (!navigator.mediaDevices?.getUserMedia || !window.AudioWorkletNode) return say("rx.nomic", true);
    let stream;
    try { stream = await navigator.mediaDevices.getUserMedia({ audio: { echoCancellation: false, noiseSuppression: false, autoGainControl: false, channelCount: 1 } }); }
    catch (e) { return say("rx.denied", true, e.name || e); }
    const s = stream.getAudioTracks()[0].getSettings();
    const on = ["echoCancellation", "noiseSuppression", "autoGainControl"].filter(k => s[k]);
    const ctx = new AudioContext({ sampleRate: RATE });
    let node;
    try {
      await ctx.audioWorklet.addModule("data:text/javascript;base64," + btoa(WORKLET));     // a data: URL also loads when the page is a local file
      node = new AudioWorkletNode(ctx, "rx-capture");
    } catch (e) {
      stream.getTracks().forEach(t => t.stop());
      ctx.close().catch(() => {});
      return say("rx.micfail", true, e.message || e);
    }
    const mute = ctx.createGain();
    mute.gain.value = 0;
    ctx.createMediaStreamSource(stream).connect(node);
    node.connect(mute).connect(ctx.destination);        // some browsers run a worklet only while it is connected to the output
    const fit = ctx.sampleRate === RATE ? x => x : resampler(ctx.sampleRate);
    mic = { stream, ctx };
    file = null;
    say(on.length ? "rx.micwarn" : "rx.miclive", on.length > 0, on.join(", "));
    begin();
    node.port.onmessage = e => {
      if (!mic) return;
      if (!exp.rx_active()) { stopMic(); return say("rx.stopped"); }
      if (!push(Int16Array.from(fit(e.data), toInt16))) { stopMic(); say("rx.cartdone"); }
    };
  }

  function bind(exports, hostApi) {
    exp = exports; host = hostApi; status = document.getElementById("rx-status");
  }
  // A microphone refusal is also shown over the page, because the panel can be below the window and an embedded console has no panel.
  async function listen() {
    if (mic) return;
    await startMic();
    if (!mic) host.note(() => status.textContent);
  }

  return { bind, pump, pace, receiveFile, listen };
})();
