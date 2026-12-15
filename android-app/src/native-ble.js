// monco ctl in the Android app: the ctl/ page uses the Web Bluetooth API, which Android's WebView
// does not have. This puts a small navigator.bluetooth in its place, on top of the native plugin
// (@capacitor-community/bluetooth-le), with just what the page uses. It also remembers the
// controller, so getDevices() gives it back and the app connects by itself when it opens.
import { BleClient } from '@capacitor-community/bluetooth-le';

const KEY = 'monco-ctl-device';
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

class Device extends EventTarget {
  constructor(id, name) {
    super();
    this.id = id; this.name = name;
    this.gatt = {
      connect: async () => {
        await init();
        await BleClient.connect(id, () => this.dispatchEvent(new Event('gattserverdisconnected')), { timeout: 8000 });
        try { await BleClient.requestConnectionPriority(id, 1); } catch (e) {}   // high: snappier knobs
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
