// Builds www/ for the Android app: the ctl/ web app as it is, plus the native Bluetooth bridge.
import { build } from 'esbuild';
import { cpSync, mkdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';

rmSync('www', { recursive: true, force: true });
mkdirSync('www');
cpSync('../ctl', 'www', { recursive: true });
rmSync('www/sw.js', { force: true });   // the app has its files already; no offline cache needed
await build({ entryPoints: ['src/native-ble.js'], bundle: true, format: 'iife', minify: true, outfile: 'www/native-ble.js' });
let html = readFileSync('www/index.html', 'utf8');
html = html.replace('<script>', '<script src="native-ble.js"></script>\n<script>');
html = html.replace("if ('serviceWorker' in navigator) navigator.serviceWorker.register('sw.js').catch(() => {});", '');
html = html.replace('<a href="../privacy.html">Privacidade</a>', '<a href="https://fx.monco.io/privacy.html">Privacidade</a>');
writeFileSync('www/index.html', html);
console.log('www/ ready');
