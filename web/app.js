/* Header, menu, dan akses API untuk semua halaman.
 * Dibuka langsung dari file (file://) = mode pratinjau dengan data contoh. */
const DEMO = location.protocol === 'file:';
const ICON = {
  chip: '<rect x="6" y="6" width="12" height="12" rx="2"/><path d="M9 2v4m6-4v4M9 18v4m6-4v4M2 9h4m-4 6h4m12-6h4m-4 6h4"/>',
  home: '<rect x="3" y="3" width="7" height="9" rx="1"/><rect x="14" y="3" width="7" height="5" rx="1"/><rect x="14" y="12" width="7" height="9" rx="1"/><rect x="3" y="16" width="7" height="5" rx="1"/>',
  wifi: '<path d="M2 9a15 15 0 0 1 20 0M5 13a10 10 0 0 1 14 0M8.5 16.5a5 5 0 0 1 7 0"/><path d="M12 20h.01"/>',
  mqtt: '<path d="M4 7h13l-3-3M20 17H7l3 3"/>',
  cert: '<path d="M12 3l8 3v6c0 5-4 8-8 9-4-1-8-4-8-9V6z"/><path d="M9 12l2 2 4-4"/>',
  up:   '<path d="M12 16V4m-5 5 5-5 5 5M4 20h16"/>'
};
const svg = n => `<svg viewBox="0 0 24 24" aria-hidden="true">${ICON[n]}</svg>`;
const $ = id => document.getElementById(id);

(function layout() {
  const pages = [['index','Dashboard','home'],['wifi','WiFi','wifi'],['mqtt','MQTT','mqtt'],
                 ['cert','Sertifikat','cert'],['update','Update','up']];
  const here = document.body.dataset.page;
  $('top').innerHTML =
    `<header><div class="ico">${svg('chip')}</div><div><h1>ESP32 MQTT TLS</h1>
     <p class="sub">Konfigurasi perangkat via web</p>
     ${DEMO ? '<p class="demo">Pratinjau: data contoh</p>' : ''}</div></header>
     <nav>${pages.map(([f,t,i]) =>
       `<a href="${f}.html" class="${f===here?'active':''}">${svg(i)}<span>${t}</span></a>`).join('')}</nav>`;
  document.querySelectorAll('[data-icon]').forEach(e => e.innerHTML = svg(e.dataset.icon));
})();

function say(text, bad) {
  const m = $('msg');
  m.textContent = text;
  m.className = bad ? 'red' : 'green';
  clearTimeout(say.t);
  say.t = setTimeout(() => m.textContent = '', 3500);
}

const SAMPLE = {
  '/api/status': {device:'esp32-01', wifi:{connected:true, ssid:'RumahMJ', ip:'192.168.1.50', rssi:-58},
    mqtt:{connected:false, info:'Sertifikat belum lengkap'}, cert:{ca:true, cert:false, key:false}, uptime:754, heap:184320, fw:'contoh'},
  '/api/mqtt': {host:'mqtt.mjmokhtar.cloud', port:8883, client_id:'esp32-01', tls:'mutual', user:'',
    enabled:true, sub:['esp32-01/commands'], pub:['esp32-01/data']},
  '/api/mqtt/messages': [{topic:'esp32-01/commands', payload:'{"CMD":"getinfo"}'}],
  '/api/cert': {ca:true, cert:false, key:false},
  '/wifiScanResult.json': {status:'done', aps:[{ssid:'RumahMJ',rssi:-52,auth:3},{ssid:'Kantor',rssi:-71,auth:3}]},
  '/wifiConnectStatus': {wifi_connect_status:3},
  '/wifiConnectInfo.json': {ap:'RumahMJ', ip:'192.168.1.50', gw:'192.168.1.1', rssi:-58},
  '/otaStatus.json': {ota_status:0, progress:0}
};

/* Semua request lewat sini. Error HTTP dilempar sebagai exception. */
async function api(url, options) {
  if (DEMO) return SAMPLE[url] !== undefined && !options?.method ? structuredClone(SAMPLE[url]) : {};
  const headers = {'X-Requested-With': 'web', ...options?.headers};
  const r = await fetch(url, {...options, headers});
  if (!r.ok) throw new Error((await r.text()) || r.status);
  const text = await r.text();
  return text ? JSON.parse(text) : {};
}
const send = (url, data, method = 'POST') =>
  api(url, {method, headers:{'Content-Type':'application/json'}, body: JSON.stringify(data)});

/* Elemen dengan teks aman (SSID dan payload MQTT berasal dari luar). */
function el(tag, text, cls) {
  const e = document.createElement(tag);
  if (text !== undefined) e.textContent = text;
  if (cls) e.className = cls;
  return e;
}