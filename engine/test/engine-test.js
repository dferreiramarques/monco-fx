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
    },
    reverb(data, mode, mix, sr) {   // mix 0..50 as stored in state
        const dt = mode === 'short' ? 0.025 : 0.08, dr = mode === 'short' ? 0.25 : 0.65, nd = mode === 'short' ? 3 : 12;
        const ds = Math.floor(dt * sr);
        let out = [...data];
        for (let d = 0; d < nd; d++) { const del = ds * (d + 1), dec = Math.pow(dr, d + 1); for (let i = del; i < data.length; i++) out[i] += data[i - del] * dec; }
        let mx = 0; for (let i = 0; i < out.length; i++) mx = Math.max(mx, Math.abs(out[i]));
        if (mx > 1) out = out.map(s => s / mx);
        return data.map((o, i) => o * (1 - mix / 100) + out[i] * (mix / 100));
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
        ['kerf.reverb', [0, 60], ref.reverb(inArr, 'short', 30, sr)],
        ['kerf.reverb', [1, 100], ref.reverb(inArr, 'long', 50, sr)],
        ['kerf.drive', [60, 0], inArr],
        // the same pedals with every parameter at its default must not change anything
        ['kerf.comp', [5.5, 70, 30, 0], ref.comp(inArr, 5.5, 70)],
        ['kerf.drive', [60, 50, 100, 0, 0], ref.drive(inArr, 60, 50)],
        ['kerf.bits', [4, 80, 1, 0], ref.bits(inArr, 4, 80)],
        ['kerf.reverb', [1, 100, 100, 100, 100], ref.reverb(inArr, 'long', 50, sr)],
        // the newer parameters
        ['kerf.comp', [6, 80, 55, -4.5], ext.comp(inArr, 6, 80, 55, -4.5)],
        ['kerf.bits', [6, 90, 8, 3], ext.bits(inArr, 6, 90, 8, 3)],
        ['kerf.drive', [70, 100, 35, 1, -6], ext.drive(inArr, 70, 100, 35, 1, -6, sr)],
        ['kerf.drive', [40, 60, 100, 1, 2], ext.drive(inArr, 40, 60, 100, 1, 2, sr)],
        ['kerf.reverb', [0, 80, 160, 130, 30], ext.reverb(inArr, 0, 80, 160, 130, 30, sr)],
        ['kerf.reverb', [1, 100, 60, 70, 100], ext.reverb(inArr, 1, 100, 60, 70, 100, sr)],
    ];
    for (const [id, params, want] of cases) {
        const h = create(id); cmp(`${id} [${params}]`, run(h, params).out, want); m._mfx_destroy(h);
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
