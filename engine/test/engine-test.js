// Checks the WebAssembly engine: catalogue, Kerf pedals against the original kerf.html maths,
// and the monco pedals for NaN/level/speed.  Run:  node engine/test/engine-test.js
const path = require('path');
const MoncoFX = require(path.join(__dirname, '../../bin/wasm/monco-fx.js'));

// ---- reference: the effect functions as they were in kerf.html ----
const ref = {
    comp(data, ratio, mix) {
        if (ratio <= 1) return data;
        const amt = (ratio - 1) / 7;
        let rms = 0; for (let i = 0; i < data.length; i++) rms += data[i] * data[i];
        rms = Math.sqrt(rms / data.length);
        const gain = rms > 0 ? 0.3 / rms : 1;
        const p = data.map(s => s * (1 + amt * (gain - 1)));
        return data.map((o, i) => o * (1 - mix / 100) + p[i] * (mix / 100));
    },
    drive(data, drive, mix) {
        const a = 1 + (drive / 100) * 10;
        return data.map(s => s * (1 - mix / 100) + Math.tanh(s * a) * (mix / 100));
    },
    bits(data, bits, mix) {
        const l = Math.pow(2, bits);
        return data.map(s => s * (1 - mix / 100) + (Math.round(s * l) / l) * (mix / 100));
    }
};

// ---- reference for the parameters added after mix (same maths as the fallback in kerf.html) ----
const dbToGain = (db) => Math.pow(10, db / 20);
const onePole = (fc, fs) => 1 - Math.exp(-2 * Math.PI * fc / fs);
const ext = {
    comp(data, ratio, mix, target, outDb) {
        if (ratio <= 1 || mix <= 0) return data;
        const amt = (ratio - 1) / 7, g0 = dbToGain(outDb);
        let rms = 0; for (let i = 0; i < data.length; i++) rms += data[i] * data[i];
        rms = Math.sqrt(rms / data.length);
        const g = 1 + amt * ((rms > 0 ? (target / 100) / rms : 1) - 1), m = mix / 100;
        return data.map(s => (s * (1 - m) + s * g * m) * g0);
    },
    bits(data, bits, mix, rate, outDb) {
        if (mix <= 0) return data;
        const l = Math.pow(2, bits), m = mix / 100, g0 = dbToGain(outDb);
        let held = 0;
        return data.map((s, i) => { if (i % rate === 0) held = Math.round(s * l) / l; return (s * (1 - m) + held * m) * g0; });
    },
    drive(data, drive, mix, tone, shape, outDb, sr) {
        if (mix <= 0) return data;
        const a = 1 + (drive / 100) * 10, m = mix / 100, g0 = dbToGain(outDb);
        const filt = tone < 100, c = filt ? onePole(200 * Math.pow(100, tone / 100), sr) : 1;
        let lp = 0;
        return data.map(s => {
            let w = shape ? Math.max(-1, Math.min(1, s * a)) : Math.tanh(s * a);
            if (filt) { lp += c * (w - lp); w = lp; }
            return (s * (1 - m) + w * m) * g0;
        });
    },
    reverb(data, mode, mixKnob, size, decay, tone, sr) {   // mix as the 0..100 knob
        const m = mixKnob * 0.5 / 100;
        if (m <= 0) return data;
        const long = mode === 1;
        const ds = Math.floor((long ? 0.08 : 0.025) * (size / 100) * sr);
        const dr = Math.min(0.95, (long ? 0.65 : 0.25) * (decay / 100)), nd = long ? 12 : 3;
        let src = data;
        if (tone < 100) { const c = onePole(500 * Math.pow(40, tone / 100), sr); let y = 0; src = data.map(x => (y += c * (x - y))); }
        const out = [...data];
        for (let d = 0; d < nd && ds > 0; d++) { const del = ds * (d + 1), dec = Math.pow(dr, d + 1); for (let i = del; i < data.length; i++) out[i] += src[i - del] * dec; }
        let mx = 0; for (let i = 0; i < out.length; i++) mx = Math.max(mx, Math.abs(out[i]));
        const norm = mx > 1 ? 1 / mx : 1;
        return data.map((o, i) => o * (1 - m) + out[i] * norm * m);
    }
};

// ---- reference for the diffuse tail of kerf.reverb: same impulse response, direct convolution ----
function reverbImpulse(fs) {
    const len = Math.round(2 * fs), h = new Float64Array(len);
    let x = 22222, sumSq = 0;
    for (let i = 0; i < len; i++) {
        x = (Math.imul(x, 1664525) + 1013904223) >>> 0;
        h[i] = (x / 4294967296 * 2 - 1) * Math.exp(-3 * i / len);
        sumSq += h[i] * h[i];
    }
    const power = Math.sqrt(sumSq / len);
    const scale = 0.0012589254117941673 * (44100 / fs) / Math.max(power, 0.000125);
    for (let i = 0; i < len; i++) h[i] *= scale;
    return h;
}
// reverb = echo train (ext.reverb), then dry*(1-m) + conv*m; returns a function index -> expected value
function reverbRef(data, mode, knob, size, decay, tone, sr) {
    const e = ext.reverb(data, mode, knob, size, decay, tone, sr).map(Math.fround);   // the engine keeps floats between stages
    const h = reverbImpulse(sr), m = knob * 0.5 / 100;
    if (m <= 0) return (i) => data[i];
    return (i) => {
        let acc = 0;
        for (let j = 0, top = Math.min(i, h.length - 1); j <= top; j++) acc += e[i - j] * h[j];
        return e[i] * (1 - m) + acc * m;
    };
}

function makeSignal(n, sr) {
    const x = new Float32Array(n);
    for (let i = 0; i < n; i++) {
        const t = i / sr, env = Math.exp(-3 * t);
        x[i] = 0.6 * env * Math.sin(2 * Math.PI * 220 * t) + 0.2 * env * Math.sin(2 * Math.PI * 1330 * t);
    }
    return x;
}

MoncoFX().then((m) => {
    const catalog = JSON.parse(m.UTF8ToString(m._mfx_catalog_json()));
    console.log(`engine ${catalog.engine}, api ${catalog.api}, ${catalog.pedals.length} pedals: ${catalog.pedals.map(p => p.id).join(', ')}`);
    const sr = 44100, n = sr;   // 1 s
    const input = makeSignal(n, sr);
    const ptr = m._malloc(n * 4);
    const idOf = (s) => { const len = m.lengthBytesUTF8(s) + 1, p = m._malloc(len); m.stringToUTF8(s, p, len); return p; };
    const create = (id) => { const s = idOf(id); const h = m._mfx_create(s, sr); m._free(s); if (!h) throw new Error('no pedal ' + id); return h; };
    const run = (h, params) => {
        params.forEach((v, i) => m._mfx_set_param(h, i, v));
        m._mfx_reset(h);
        m.HEAPF32.set(input, ptr >> 2);
        const t0 = process.hrtime.bigint();
        m._mfx_process(h, ptr, n);
        const ms = Number(process.hrtime.bigint() - t0) / 1e6;
        return { out: m.HEAPF32.slice(ptr >> 2, (ptr >> 2) + n), ms };
    };
    let fail = 0;
    const cmp = (name, got, want) => {
        let err = 0; for (let i = 0; i < n; i++) err = Math.max(err, Math.abs(got[i] - Math.fround(want[i])));
        const ok = err < 1e-6; if (!ok) fail++;
        console.log(`${ok ? 'ok  ' : 'FAIL'} ${name}: max diff ${err.toExponential(2)}`);
    };
    const inArr = Array.from(input);
    const cases = [
        ['kerf.comp', [5.5, 70], ref.comp(inArr, 5.5, 70)],
        ['kerf.comp', [1, 70], inArr],
        ['kerf.bits', [4, 80], ref.bits(inArr, 4, 80)],
        ['kerf.drive', [60, 50], ref.drive(inArr, 60, 50)],
        ['kerf.drive', [60, 0], inArr],
        // the same pedals with every parameter at its default must not change anything
        ['kerf.comp', [5.5, 70, 30, 0], ref.comp(inArr, 5.5, 70)],
        ['kerf.drive', [60, 50, 100, 0, 0], ref.drive(inArr, 60, 50)],
        ['kerf.bits', [4, 80, 1, 0], ref.bits(inArr, 4, 80)],
        // the newer parameters
        ['kerf.comp', [6, 80, 55, -4.5], ext.comp(inArr, 6, 80, 55, -4.5)],
        ['kerf.bits', [6, 90, 8, 3], ext.bits(inArr, 6, 90, 8, 3)],
        ['kerf.drive', [70, 100, 35, 1, -6], ext.drive(inArr, 70, 100, 35, 1, -6, sr)],
        ['kerf.drive', [40, 60, 100, 1, 2], ext.drive(inArr, 40, 60, 100, 1, 2, sr)],
    ];
    for (const [id, params, want] of cases) {
        const h = create(id); cmp(`${id} [${params}]`, run(h, params).out, want); m._mfx_destroy(h);
    }
    // Reverb: echo train + diffuse tail. Checked on the first 3000 samples and 60 spread over the rest.
    const idx = [...Array(3000).keys(), ...Array.from({ length: 60 }, (_, k) => 3000 + Math.floor(k * (n - 3001) / 59))];
    const reverbCases = [
        [[0, 60], [0, 60, 100, 100, 100]],
        [[1, 100], [1, 100, 100, 100, 100]],
        [[0, 80, 160, 130, 30], [0, 80, 160, 130, 30]],
        [[1, 100, 60, 70, 100], [1, 100, 60, 70, 100]],
        [[1, 0], [1, 0, 100, 100, 100]],
    ];
    for (const [params, full] of reverbCases) {
        const h = create('kerf.reverb');
        const { out, ms } = run(h, params);
        const want = reverbRef(inArr, ...full, sr);
        let err = 0; for (const i of idx) err = Math.max(err, Math.abs(out[i] - Math.fround(want(i))));
        const ok = err < 1e-6; if (!ok) fail++;
        console.log(`${ok ? 'ok  ' : 'FAIL'} kerf.reverb [${params}]: max diff ${err.toExponential(2)}, ${ms.toFixed(1)} ms for 1 s`);
        m._mfx_destroy(h);
    }
    // Tails: the reverb asks for its last echo plus 2 s; with Mix at 0, nothing
    {
        const h = create('kerf.reverb'), d = create('kerf.drive');
        [1, 100].forEach((v, i) => m._mfx_set_param(h, i, v));
        const want = Math.floor(0.08 * sr) * 12 + 2 * sr, got = m._mfx_tail_samples(h);
        m._mfx_set_param(h, 1, 0);
        const none = m._mfx_tail_samples(h), others = m._mfx_tail_samples(d);
        const ok = got === want && none === 0 && others === 0; if (!ok) fail++;
        console.log(`${ok ? 'ok  ' : 'FAIL'} tail samples: reverb ${got} (want ${want}), mix 0 -> ${none}, drive -> ${others}`);
        m._mfx_destroy(h); m._mfx_destroy(d);
    }
    // Streaming mode (plugins): blocks of any size must give the same result as one call
    const runStreaming = (id, params, sizes) => {
        const h = create(id);
        m._mfx_set_streaming(h, 1);
        params.forEach((v, i) => m._mfx_set_param(h, i, v));
        m._mfx_reset(h);
        m.HEAPF32.set(input, ptr >> 2);
        for (let pos = 0, k = 0; pos < n; k++) {
            const len = Math.min(sizes[k % sizes.length], n - pos);
            m._mfx_process(h, ptr + pos * 4, len);
            pos += len;
        }
        m._mfx_destroy(h);
        return m.HEAPF32.slice(ptr >> 2, (ptr >> 2) + n);
    };
    // Reverb, streaming: the echoes without peak normalisation, the diffuse tail 256 samples late
    function reverbStreamRef(data, mode, knob, size, decay, tone) {
        const mw = knob * 0.5 / 100, long = mode === 1;
        const ds = Math.floor((long ? 0.08 : 0.025) * (size / 100) * sr);
        const dr = Math.min(0.95, (long ? 0.65 : 0.25) * (decay / 100)), nd = long ? 12 : 3;
        let src = data;
        if (tone < 100) { const c = onePole(500 * Math.pow(40, tone / 100), sr); let y = 0; src = data.map(x => (y += c * (x - y))).map(Math.fround); }
        const e = data.map((x, i) => {
            let v = x;
            for (let d = 0; d < nd && ds > 0; d++) { const j = i - ds * (d + 1); if (j >= 0) v += src[j] * Math.pow(dr, d + 1); }
            return Math.fround(x * (1 - mw) + v * mw);
        });
        const h = reverbImpulse(sr);
        return (i) => {
            let acc = 0;
            const t = i - 256;
            for (let j = 0, top = Math.min(t, h.length - 1); j <= top; j++) acc += e[t - j] * h[j];
            return e[i] * (1 - mw) + acc * mw;
        };
    }
    for (const params of [[0, 60, 100, 100, 100], [1, 100, 140, 120, 40]]) {
        const a = runStreaming('kerf.reverb', params, [4096]);
        const b = runStreaming('kerf.reverb', params, [64, 300, 1, 1023, 128]);
        const want = reverbStreamRef(inArr, ...params);
        let err = 0, blk = 0;
        for (const i of idx) err = Math.max(err, Math.abs(a[i] - Math.fround(want(i))));
        if (!(err >= 0)) err = Infinity;
        for (let i = 0; i < n; i++) blk = Math.max(blk, Math.abs(a[i] - b[i]));
        const ok = err < 1e-5 && blk === 0; if (!ok) fail++;
        console.log(`${ok ? 'ok  ' : 'FAIL'} kerf.reverb streaming [${params}]: max diff ${err.toExponential(2)}, block sizes ${blk.toExponential(2)}`);
    }
    {
        const a = runStreaming('kerf.comp', [8, 100, 30, 0], [4096]);
        const b = runStreaming('kerf.comp', [8, 100, 30, 0], [17, 512, 3]);
        let blk = 0, bad = 0, ms = 0;
        for (let i = 0; i < n; i++) { blk = Math.max(blk, Math.abs(a[i] - b[i])); if (!Number.isFinite(a[i])) bad++; }
        let msIn = 0;
        for (let i = n / 2; i < n; i++) { ms += a[i] * a[i]; msIn += input[i] * input[i]; }
        // the input fades by 26 dB/s; the running RMS lags it, so the comp lifts it towards 0.3 without reaching it
        const rms = Math.sqrt(ms / (n / 2)), rmsIn = Math.sqrt(msIn / (n / 2));
        const ok = blk === 0 && !bad && rms > 1.3 * rmsIn && rms < 0.3; if (!ok) fail++;
        console.log(`${ok ? 'ok  ' : 'FAIL'} kerf.comp streaming: rms of the 2nd half ${rmsIn.toFixed(3)} -> ${rms.toFixed(3)} (target 0.3), block sizes ${blk.toExponential(2)}`);
    }
    for (const p of catalog.pedals.filter(p => p.group === 'monco')) {
        const h = create(p.id);
        const { out, ms } = run(h, []);
        let peak = 0, bad = 0; for (const v of out) { if (!Number.isFinite(v)) bad++; peak = Math.max(peak, Math.abs(v)); }
        if (bad || peak === 0) fail++;
        console.log(`${bad || peak === 0 ? 'FAIL' : 'ok  '} ${p.id}: peak ${peak.toFixed(3)}, ${bad} non-finite, ${ms.toFixed(1)} ms for 1 s`);
        m._mfx_destroy(h);
    }
    if (m._mfx_create(idOf('nope'), sr) !== 0) { fail++; console.log('FAIL unknown id should give NULL'); }
    console.log(fail ? `${fail} failed` : 'all passed');
    process.exit(fail ? 1 : 0);
});
