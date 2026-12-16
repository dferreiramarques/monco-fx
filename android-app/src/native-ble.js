// monco ctl in the Android app: the ctl/ page uses the Web Bluetooth API, which Android's WebView
// does not have. This puts a small navigator.bluetooth in its place, on top of the native plugin
// (@capacitor-community/bluetooth-le), with just what the page uses. It also remembers the
// controller, so getDevices() gives it back and the app connects by itself when it opens.
import { BleClient } from '@capacitor-community/bluetooth-le';

const KEY = 'monco-ctl-device';
const NUS = '6e400001-b5a3-f393-e0a9-e50e24dcca9e';
let ready = null;
const init = () => ready || (ready = BleClient.initialize({ androidNeverForLocation: true }).then(() =>
  BleClient.setDisplayStrings({ scanning: 'À procura…', cancel: 'Cancelar', availableDevices: 'Controladores', noDeviceFound: 'Nenhum controlador encontrado' }).catch(() => {})));

class Characteristic {
  constructor(device, service, uuid) { this.device = device; this.service = service; this.uuid = uuid; this.listeners = []; }
  addEventListener(type, fn) { if (type === 'characteristicvaluechanged') this.listeners.push(fn); }
  async startNotifications() {
    await BleClient.startNotifications(this.device.id, this.service, this.uuid, value => {
      for (const fn of this.listeners) fn({ target: { value } });
    });
    return this;
  }
  writeValueWithoutResponse(bytes) {
    const dv = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
    return BleClient.writeWithoutResponse(this.device.id, this.service, this.uuid, dv);
  }
}

// Scans up to 5 s for the controller: the remembered one, or any monco-ctl (then it is remembered)
async function find(id) {
  let found = null;
  await BleClient.requestLEScan({ services: [NUS] }, r => {
    if (!found && (r.device.deviceId === id || (r.device.name || r.localName || '').startsWith('monco'))) found = r.device;
  });
  for (let t = 0; t < 50 && !found; ++t) await new Promise(res => setTimeout(res, 100));
  await BleClient.stopLEScan();
  if (!found) throw new Error('monco-ctl not found');
  localStorage.setItem(KEY, JSON.stringify({ id: found.deviceId, name: found.name || 'monco-ctl' }));
  return found.deviceId;
}

class Device extends EventTarget {
  constructor(id, name) {
    super();
    this.id = id; this.name = name;
    this.gatt = {
      connect: async () => {
        await init();
        const lost = () => this.dispatchEvent(new Event('gattserverdisconnected'));
        try {
          await BleClient.connect(this.id, lost, { timeout: 6000 });
        } catch (e) {
          // Android often can't reach a device it hasn't seen lately: look for it, then try again
          this.id = await find(this.id);
          await BleClient.connect(this.id, lost, { timeout: 8000 });
        }
        try { await BleClient.requestConnectionPriority(this.id, 1); } catch (e) {}   // high: snappier knobs
        return { getPrimaryService: async service => ({ getCharacteristic: async c => new Characteristic(this, service, c) }) };
      },
    };
  }
}

const saved = () => { try { return JSON.parse(localStorage.getItem(KEY)); } catch (e) { return null; } };

const bluetooth = {
  async requestDevice(options) {
    await init();
    const services = [];
    for (const f of (options && options.filters) || []) if (f.services) services.push(...f.services);
    const d = await BleClient.requestDevice({ services, optionalServices: (options && options.optionalServices) || [] });
    localStorage.setItem(KEY, JSON.stringify({ id: d.deviceId, name: d.name || 'monco-ctl' }));
    return new Device(d.deviceId, d.name || 'monco-ctl');
  },
  async getDevices() {
    const s = saved();
    return s ? [new Device(s.id, s.name)] : [];
  },
};

Object.defineProperty(navigator, 'bluetooth', { value: bluetooth, configurable: true });
