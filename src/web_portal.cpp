#include "web_portal.h"
#include "power_manager.h"
#include <ArduinoJson.h>
#include <Update.h>

static const uint16_t kDnsPort = 53;
static const IPAddress kApIp(192, 168, 4, 1);
static const IPAddress kApNetmask(255, 255, 255, 0);

static const char kPortalHtml[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>HA E-Ink Tile Setup</title>
<style>
  :root {
    --paper-bg: #e4e3dd;
    --paper:    #f6f5f0;
    --surface:  #ffffff;
    --gray-lt:  #d5d4ce;
    --gray-md:  #8c8b85;
    --gray-dk:  #4a4a46;
    --black:    #161616;
    --red-lt:   #f7dede;
    --red-pink: #e58e8e;
    --red:      #c61e1e;
    --red-dk:   #7c1212;
  }
  * { box-sizing: border-box; }
  body {
    font-family: Roboto, system-ui, -apple-system, sans-serif;
    background: var(--paper-bg);
    color: var(--black);
    margin: 0;
    padding: 20px 12px;
  }
  .wrap { max-width: 680px; margin: 0 auto; }

  /* Enlightenment + E-Paper Top Titlebar */
  .titlebar {
    display: flex;
    align-items: stretch;
    height: 42px;
    background: var(--paper);
    user-select: none;
  }
  .tb-red {
    background: var(--red);
    color: var(--surface);
    display: flex;
    align-items: center;
    padding: 0 10px 0 14px;
    font-weight: 600;
    font-size: 1.02rem;
    letter-spacing: 0.01em;
    white-space: nowrap;
    flex: 1 1 auto;
  }
  .tb-ver {
    margin-left: 8px;
    font-size: 0.74rem;
    font-weight: 700;
    opacity: 0.9;
    background: rgba(255, 255, 255, 0.18);
    padding: 2px 6px;
    border-radius: 2px;
    letter-spacing: 0.03em;
  }
  .tb-ver:empty { display: none; }
  .tb-slashes {
    width: 42px;
    height: 42px;
    flex: 0 0 42px;
    display: block;
  }
  .tb-clock {
    display: flex;
    align-items: center;
    justify-content: flex-end;
    padding: 0 12px 0 8px;
    font-weight: 800;
    font-size: 1.38rem;
    letter-spacing: 0.02em;
    color: var(--black);
    min-width: 78px;
  }

  /* Desktop Window Frame starting right below the Red Titlebar */
  .win {
    background: var(--paper);
    border: 2px solid var(--black);
    box-shadow: 4px 4px 0 rgba(22, 22, 22, 0.14);
  }
  .telemetry {
    display: grid;
    grid-template-columns: 1fr 1fr;
    border-bottom: 1px solid var(--black);
    background: var(--surface);
  }
  .tel-cell { padding: 12px 16px; }
  .tel-cell + .tel-cell { border-left: 1px solid var(--gray-lt); }
  .tel-lbl {
    font-size: 0.72rem;
    font-weight: 700;
    letter-spacing: 0.08em;
    text-transform: uppercase;
    color: var(--gray-dk);
    margin-bottom: 2px;
  }
  .tel-val {
    font-size: 1.55rem;
    font-weight: 800;
    color: var(--black);
    line-height: 1.15;
  }
  .tel-sub {
    font-size: 0.82rem;
    color: var(--gray-dk);
    margin-top: 2px;
  }
  .badge-err { color: var(--red); font-weight: 700; }

  .win-body { padding: 14px; }
  .card {
    background: var(--surface);
    border: 1px solid var(--gray-lt);
    padding: 11px 14px;
    margin-bottom: 11px;
  }
  .card h2 {
    font-size: 0.8rem;
    font-weight: 800;
    text-transform: uppercase;
    letter-spacing: 0.07em;
    margin: 0 0 9px 0;
    color: var(--black);
    border-bottom: 1.5px solid var(--black);
    padding-bottom: 4px;
    display: flex;
    align-items: center;
    gap: 7px;
  }
  .card h2::before {
    content: "";
    display: inline-block;
    width: 8px;
    height: 8px;
    background: var(--red);
  }
  .row { display: flex; flex-direction: column; margin-bottom: 8px; }
  .row:last-child { margin-bottom: 0; }
  .grid2 .row { margin-bottom: 0; }
  .row label {
    font-size: 0.8rem;
    font-weight: 600;
    color: var(--gray-dk);
    margin-bottom: 3px;
  }
  input, select {
    background: var(--paper);
    color: var(--black);
    border: 1.5px solid var(--gray-md);
    border-radius: 2px;
    padding: 6px 9px;
    font-size: 0.9rem;
    font-family: inherit;
  }
  input:focus, select:focus {
    outline: none;
    border-color: var(--red);
    background: var(--surface);
    box-shadow: 0 0 0 2px var(--red-lt);
  }
  .pw-wrap { position: relative; display: flex; align-items: center; }
  .pw-wrap input { width: 100%; padding-right: 38px; }
  button.eye-btn {
    position: absolute;
    right: 4px;
    background: transparent;
    border: none;
    color: var(--gray-dk);
    padding: 5px;
    cursor: pointer;
    display: flex;
    align-items: center;
    justify-content: center;
  }
  button.eye-btn:hover { color: var(--red); background: var(--red-lt); }
  .grid2 { display: grid; grid-template-columns: 1fr 1fr; gap: 8px 12px; margin-bottom: 8px; }
  .grid2:last-child { margin-bottom: 0; }
  @media (max-width: 540px) {
    .grid2, .telemetry { grid-template-columns: 1fr; }
    .tel-cell + .tel-cell { border-left: none; border-top: 1px solid var(--gray-lt); }
  }

  .btns { display: flex; flex-wrap: wrap; gap: 10px; margin-top: 4px; }
  button {
    background: var(--black);
    color: var(--surface);
    border: 1.5px solid var(--black);
    border-radius: 2px;
    padding: 9px 15px;
    font-size: 0.88rem;
    font-weight: 700;
    letter-spacing: 0.02em;
    cursor: pointer;
    font-family: inherit;
  }
  button:hover { background: #30302d; }
  button.sec {
    background: var(--paper);
    color: var(--black);
    border: 1.5px solid var(--black);
  }
  button.sec:hover { background: var(--gray-lt); }
  button.red {
    background: var(--red);
    color: var(--surface);
    border-color: var(--red-dk);
  }
  button.red:hover { background: var(--red-dk); }

  #scanList { margin-top: 8px; display: flex; flex-wrap: wrap; gap: 6px; }
  #scanList:empty { display: none; }
  .net-pill {
    background: var(--paper);
    border: 1px solid var(--gray-md);
    color: var(--black);
    padding: 4px 10px;
    border-radius: 2px;
    font-size: 0.8rem;
    font-weight: 600;
    cursor: pointer;
  }
  .net-pill:hover {
    border-color: var(--red);
    background: var(--red-lt);
    color: var(--red-dk);
  }

  #msg {
    display: inline-block;
    margin-top: 10px;
    font-size: 0.86rem;
    font-weight: 700;
    color: var(--red-dk);
    background: var(--red-lt);
    padding: 4px 10px;
    border-left: 3px solid var(--red);
  }
  #msg:empty { display: none; }
  .ota-row { display: flex; flex-wrap: wrap; align-items: center; gap: 8px; }
  .ota-row input[type="file"] { flex: 1 1 220px; padding: 5px 8px; }
  .ota-bar {
    width: 100%;
    height: 10px;
    background: var(--paper);
    border: 1px solid var(--gray-md);
    border-radius: 2px;
    margin-top: 8px;
    overflow: hidden;
    display: none;
  }
  .ota-fill {
    height: 100%;
    width: 0%;
    background: var(--red);
    transition: width 0.12s linear;
  }
  #otaMsg {
    margin-top: 6px;
    font-size: 0.84rem;
    font-weight: 600;
    color: var(--gray-dk);
  }
  #otaMsg:empty { display: none; }
</style>
</head>
<body>
<div class="wrap">
  <div class="titlebar">
    <div class="tb-red">HA E-Ink Tile &mdash; Setup<span class="tb-ver" id="hdrVer"></span></div>
    <svg class="tb-slashes" viewBox="0 0 42 42" preserveAspectRatio="none" aria-hidden="true">
      <polygon points="0,0 10,0 0,42" fill="#c61e1e"/>
      <polygon points="14,0 24,0 14,42 4,42" fill="#c61e1e"/>
      <polygon points="29,0 35,0 25,42 19,42" fill="#c61e1e"/>
      <polygon points="40,0 42,0 32,42 30,42" fill="#c61e1e"/>
    </svg>
    <div class="tb-clock" id="hdrClock">--:--</div>
  </div>

  <div class="win">
    <div class="telemetry">
      <div class="tel-cell">
        <div class="tel-lbl">Temperatur / Luftfeuchte</div>
        <div class="tel-val" id="liveSensor">--.- &deg;C &nbsp;|&nbsp; -- %</div>
      </div>
      <div class="tel-cell">
        <div class="tel-lbl">Connectivity</div>
        <div class="tel-sub" id="liveConn">Loading status...</div>
      </div>
    </div>

    <div class="win-body">
      <div class="card">
        <h2>Device &amp; Display</h2>
        <div class="grid2">
          <div class="row">
            <label>Device Name (Home Assistant)</label>
            <input type="text" id="device_name" maxlength="47">
          </div>
          <div class="row">
            <label>Network Hostname</label>
            <input type="text" id="hostname" maxlength="31">
          </div>
        </div>
        <div class="row">
          <label>Display Language / Locale</label>
          <!-- Localized RFC 822 / RFC 1123 style date preview ("<weekday>, DD Mon YYYY") -->
          <select id="locale">
            <option value="de">Deutsch (Dienstag, 10 Nov 2026 | TEMPERATUR / LUFTFEUCHTE)</option>
            <option value="en">English (Tuesday, 10 Nov 2026 | TEMPERATURE / HUMIDITY)</option>
          </select>
        </div>
        <div class="grid2">
          <div class="row">
            <label>Display Type</label>
            <select id="display_type">
              <option value="auto" id="display_type_auto_opt">Auto-Detect</option>
              <option value="e2266js0c1">VUSION 2.6&quot; BWR (E2266JS0C1, 296&times;152)</option>
              <option value="e2290js0f1">VUSION 2.9&quot; BWR (E2290JS0F1, 384&times;168)</option>
            </select>
          </div>
          <div class="row">
            <label>Display Orientation</label>
            <select id="flip_display">
              <option value="false">Normal (0&deg;)</option>
              <option value="true">Flipped (180&deg;)</option>
            </select>
          </div>
        </div>
      </div>

      <div class="card">
        <h2>Wi-Fi Setup</h2>
        <div class="row">
          <label>Wi-Fi SSID</label>
          <div style="display:flex;gap:8px;">
            <input type="text" id="wifi_ssid" maxlength="63" style="flex:1;">
            <button type="button" class="sec" onclick="scanWifi()">Scan Wi-Fi</button>
          </div>
          <div id="scanList"></div>
        </div>
        <div class="row">
          <label>Wi-Fi Password (leave unchanged to keep current)</label>
          <div class="pw-wrap">
            <input type="password" id="wifi_password" maxlength="63" autocomplete="new-password">
            <button type="button" class="eye-btn" onclick="togglePw('wifi_password', this)" title="Show/Hide Password" aria-label="Show/Hide Password"></button>
          </div>
        </div>
      </div>

      <div class="card">
        <h2>Home Assistant / MQTT Broker</h2>
        <div class="grid2">
          <div class="row">
            <label>MQTT Broker Host / IP</label>
            <input type="text" id="mqtt_host" maxlength="63" placeholder="e.g. 192.168.1.100">
          </div>
          <div class="row">
            <label>MQTT Port</label>
            <input type="number" id="mqtt_port" min="1" max="65535" value="1883">
          </div>
        </div>
        <div class="grid2">
          <div class="row">
            <label>MQTT Username (optional)</label>
            <input type="text" id="mqtt_user" maxlength="47">
          </div>
          <div class="row">
            <label>MQTT Password (optional)</label>
            <div class="pw-wrap">
              <input type="password" id="mqtt_password" maxlength="63" autocomplete="new-password">
              <button type="button" class="eye-btn" onclick="togglePw('mqtt_password', this)" title="Show/Hide Password" aria-label="Show/Hide Password"></button>
            </div>
          </div>
        </div>
      </div>

      <div class="card">
        <h2>Sensor &amp; Calibration</h2>
        <div class="row">
          <label>Climate Sensor Source</label>
          <select id="sensor_type">
            <option value="auto">Auto-Detect (SHT40/41/45 &rarr; AM2303/DHT22 &rarr; Built-in EPD)</option>
            <option value="sht4x">SHT40 / SHT41 / SHT45 (I2C: GPIO 21/22)</option>
            <option value="dht22">AM2303 / DHT22 (GPIO 32)</option>
            <option value="epd">Built-in EPD Temperature Sensor (no humidity)</option>
          </select>
        </div>
        <div class="grid2">
          <div class="row">
            <label>Temperature Offset (&deg;C)</label>
            <input type="number" step="0.1" id="temp_offset_c" value="0.0">
          </div>
          <div class="row">
            <label>Humidity Offset (% RH)</label>
            <input type="number" step="0.5" id="humid_offset_pct" value="0.0">
          </div>
        </div>
      </div>

      <div class="card">
        <h2>Buttons (Home Assistant MQTT)</h2>
        <div class="row">
          <label>Button Input Mode</label>
          <select id="button_mode" onchange="rebuildButtonPinOptions()">
            <option value="gpio">Mechanical Pushbuttons (Active-Low to GND, INPUT_PULLUP)</option>
            <option value="touch">Capacitive Touch Pins (ESP32 Native touchRead, 0 Resistors)</option>
          </select>
        </div>
        <div class="grid2">
          <div class="row">
            <label id="btn1_gpio_lbl">Button 1 GPIO</label>
            <select id="btn1_gpio" class="btn-gpio" onchange="syncButtonPinOptions()"></select>
          </div>
          <div class="row">
            <label>Button 1 Name</label>
            <input type="text" id="btn1_name" maxlength="23" placeholder="Button 1">
          </div>
          <div class="row">
            <label>Button 2 GPIO</label>
            <select id="btn2_gpio" class="btn-gpio" onchange="syncButtonPinOptions()"></select>
          </div>
          <div class="row">
            <label>Button 2 Name</label>
            <input type="text" id="btn2_name" maxlength="23" placeholder="Button 2">
          </div>
          <div class="row">
            <label>Button 3 GPIO</label>
            <select id="btn3_gpio" class="btn-gpio" onchange="syncButtonPinOptions()"></select>
          </div>
          <div class="row">
            <label>Button 3 Name</label>
            <input type="text" id="btn3_name" maxlength="23" placeholder="Button 3">
          </div>
          <div class="row">
            <label>Button 4 GPIO</label>
            <select id="btn4_gpio" class="btn-gpio" onchange="syncButtonPinOptions()"></select>
          </div>
          <div class="row">
            <label>Button 4 Name</label>
            <input type="text" id="btn4_name" maxlength="23" placeholder="Button 4">
          </div>
        </div>
      </div>

      <div class="btns">
        <button type="button" onclick="saveConfig()">Save Configuration</button>
        <button type="button" class="sec" onclick="triggerRefresh()">Full E-Paper Refresh</button>
        <button type="button" class="red" onclick="rebootDevice()">Reboot ESP32</button>
      </div>
      <div id="msg"></div>

      <div class="card" style="margin-top:12px;margin-bottom:0;">
        <h2>Firmware Update (OTA)</h2>
        <div class="row" style="margin-bottom:10px;">
          <label>GitHub Releases (<span id="otaCurVer">v--</span>)</label>
          <div class="ota-row">
            <span id="otaGhStatus" style="font-size:0.86rem;flex:1 1 200px;">Checking...</span>
            <button type="button" class="sec" onclick="checkGithubOta()">Check Updates</button>
            <button type="button" id="otaInstallBtn" class="red" style="display:none;" onclick="installGithubOta()">Install Update</button>
          </div>
        </div>
        <div class="row">
          <label>Manual upload of compiled <code>firmware.bin</code> (preserves NVS settings)</label>
          <div class="ota-row">
            <input type="file" id="ota_file" accept=".bin,application/octet-stream">
            <button type="button" id="otaBtn" class="sec" onclick="uploadOta()">Upload Firmware</button>
          </div>
          <div class="ota-bar" id="otaBar"><div class="ota-fill" id="otaFill"></div></div>
          <div id="otaMsg"></div>
        </div>
      </div>
    </div>
  </div>
</div>

<script>
const BTN_PIN_OPTS = [
  [-1, 'Unused'], [4, 'GPIO 4'], [16, 'GPIO 16'], [17, 'GPIO 17'],
  [18, 'GPIO 18'], [19, 'GPIO 19'], [23, 'GPIO 23'], [33, 'GPIO 33']
];
const TOUCH_PIN_OPTS = [
  [-1, 'Unused'], [4, 'GPIO 4 (T0)'], [12, 'GPIO 12 (T5)'],
  [32, 'GPIO 32 (T9)'], [33, 'GPIO 33 (T8)']
];
const BTN_GPIO_IDS = ['btn1_gpio','btn2_gpio','btn3_gpio','btn4_gpio'];
const fields = ['device_name','hostname','locale','display_type','flip_display','sensor_type','wifi_ssid','wifi_password',
                'mqtt_host','mqtt_port','mqtt_user','mqtt_password','temp_offset_c','humid_offset_pct',
                'button_mode','btn1_gpio','btn1_name','btn2_gpio','btn2_name','btn3_gpio','btn3_name','btn4_gpio','btn4_name'];

function rebuildButtonPinOptions(preserveValues) {
  const mode = document.getElementById('button_mode').value;
  const opts = (mode === 'touch') ? TOUCH_PIN_OPTS : BTN_PIN_OPTS;
  const validVals = new Set(opts.map(([v]) => String(v)));
  BTN_GPIO_IDS.forEach((id, idx) => {
    const sel = document.getElementById(id);
    const prev = preserveValues ? preserveValues[idx] : sel.value;
    sel.innerHTML = '';
    opts.forEach(([val, lbl]) => {
      const o = document.createElement('option');
      o.value = String(val);
      o.textContent = lbl;
      sel.appendChild(o);
    });
    sel.value = validVals.has(String(prev)) ? String(prev) : '-1';
  });
  syncButtonPinOptions();
}
rebuildButtonPinOptions();

function syncButtonPinOptions() {
  const chosen = BTN_GPIO_IDS.map(id => document.getElementById(id).value);
  BTN_GPIO_IDS.forEach((id, idx) => {
    const sel = document.getElementById(id);
    Array.from(sel.options).forEach(o => {
      if (o.value === '-1') { o.disabled = false; return; }
      o.disabled = chosen.some((v, j) => j !== idx && v === o.value);
    });
  });
}

const EYE_OPEN_SVG = '<svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M1 12s4-8 11-8 11 8 11 8-4 8-11 8-11-8-11-8z"/><circle cx="12" cy="12" r="3"/></svg>';
const EYE_OFF_SVG  = '<svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M17.94 17.94A10.07 10.07 0 0 1 12 20c-7 0-11-8-11-8a18.45 18.45 0 0 1 5.06-5.94M9.9 4.24A9.12 9.12 0 0 1 12 4c7 0 11 8 11 8a18.5 18.5 0 0 1-2.16 3.19m-6.72-1.07a3 3 0 1 1-4.24-4.24"/><line x1="1" y1="1" x2="23" y2="23"/></svg>';

document.querySelectorAll('.eye-btn').forEach(b => { b.innerHTML = EYE_OPEN_SVG; });

function tickClock() {
  const now = new Date();
  const hh = String(now.getHours()).padStart(2, '0');
  const mm = String(now.getMinutes()).padStart(2, '0');
  document.getElementById('hdrClock').textContent = `${hh}:${mm}`;
}
tickClock();
setInterval(tickClock, 10000);

async function togglePw(id, btn) {
  const el = document.getElementById(id);
  if (!el) return;
  if (el.type === 'password') {
    if (el.value === '********') {
      try {
        const r = await fetch('/api/config?reveal=1');
        const d = await r.json();
        if (d.config && d.config[id] !== undefined) el.value = d.config[id];
      } catch (e) {}
    }
    el.type = 'text';
    btn.innerHTML = EYE_OFF_SVG;
  } else {
    el.type = 'password';
    btn.innerHTML = EYE_OPEN_SVG;
  }
}

async function loadConfig() {
  try {
    const r = await fetch('/api/config');
    const d = await r.json();
    if (d.config && d.config.button_mode !== undefined) {
      document.getElementById('button_mode').value = String(d.config.button_mode);
    }
    rebuildButtonPinOptions(BTN_GPIO_IDS.map(k => d.config ? d.config[k] : -1));
    fields.forEach(k => {
      const el = document.getElementById(k);
      if (el && d.config[k] !== undefined) el.value = String(d.config[k]);
    });
    syncButtonPinOptions();
    updateStatus(d);
  } catch (e) {}
}

function updateStatus(d) {
  const s = d.status || {};
  if (s.fw_version) {
    document.getElementById('hdrVer').textContent = `v${s.fw_version}`;
    document.getElementById('otaCurVer').textContent = `installed: v${s.fw_version}`;
  }
  const ghEl = document.getElementById('otaGhStatus');
  const instBtn = document.getElementById('otaInstallBtn');
  if (ghEl && instBtn) {
    if (s.ota_in_progress) {
      ghEl.innerHTML = `<span class="badge-err">Installing v${s.latest_version || ''}... (${s.ota_percentage || 0}%)</span>`;
      instBtn.style.display = 'none';
    } else if (s.update_available && s.latest_version) {
      const link = s.release_url ? ` (<a href="${s.release_url}" target="_blank" rel="noopener">notes</a>)` : '';
      ghEl.innerHTML = `<span class="badge-err">Update available: v${s.latest_version}</span>${link}`;
      instBtn.textContent = `Install v${s.latest_version}`;
      instBtn.style.display = '';
    } else if (s.ota_error) {
      ghEl.textContent = `Check error: ${s.ota_error}`;
      instBtn.style.display = 'none';
    } else if (s.latest_version) {
      ghEl.textContent = `Up to date (latest: v${s.latest_version})`;
      instBtn.style.display = 'none';
    } else {
      ghEl.textContent = 'Not checked yet';
      instBtn.style.display = 'none';
    }
  }
  const src = (s.sensor_source && s.sensor_source !== 'None')
    ? ` <span style="font-size:0.75rem;color:var(--gray-dk);">(${s.sensor_source})</span>`
    : '';
  if (s.temp_valid && s.humid_valid) {
    document.getElementById('liveSensor').innerHTML =
      `${Number(s.temperature_c).toFixed(1)} &deg;C &nbsp;|&nbsp; ${Number(s.humidity_pct).toFixed(0)} %${src}`;
  } else if (s.temp_valid) {
    document.getElementById('liveSensor').innerHTML =
      `${Number(s.temperature_c).toFixed(1)} &deg;C &nbsp;|&nbsp; N/A${src}`;
  } else {
    document.getElementById('liveSensor').innerHTML =
      `<span class="badge-err">Sensor: N/A</span>`;
  }

  const autoOpt = document.getElementById('display_type_auto_opt');
  if (autoOpt) {
    autoOpt.textContent = (s.display_detected && s.display_detected !== 'Unknown')
      ? `Auto-Detect (${s.display_detected})`
      : 'Auto-Detect';
  }

  const wf = s.wifi_connected
    ? `<b>Wi-Fi:</b> ${s.ip} (${s.rssi} dBm)`
    : `<span class="badge-err"><b>AP Mode:</b> ${s.ap_ssid} (192.168.4.1)</span>`;
  const mq = s.mqtt_connected
    ? `<b>Home Assistant MQTT:</b> OK`
    : `<span class="badge-err"><b>MQTT:</b> Disconnected</span>`;
  const dp = s.display_active ? `<br><b>Display:</b> ${s.display_active}` : '';
  const bt = s.last_button ? `<br><b>Last Button:</b> ${s.last_button}` : '';
  document.getElementById('liveConn').innerHTML = `${wf}<br>${mq}${dp}${bt}`;
}

async function saveConfig() {
  const payload = {};
  fields.forEach(k => {
    const el = document.getElementById(k);
    if (!el) return;
    if (k === 'flip_display') payload[k] = (el.value === 'true');
    else payload[k] = (el.type === 'number' || BTN_GPIO_IDS.includes(k)) ? Number(el.value) : el.value;
  });
  document.getElementById('msg').textContent = 'Saving to NVS...';
  try {
    const r = await fetch('/api/config', {
      method: 'POST',
      headers: {'Content-Type': 'application/json'},
      body: JSON.stringify(payload)
    });
    const d = await r.json();
    document.getElementById('msg').textContent = r.ok ? (d.message || 'Saved!') : (d.error || 'Error saving config');
    if (r.ok) setTimeout(loadConfig, 800);
  } catch (e) {
    document.getElementById('msg').textContent = 'Connection changed or saving completed.';
  }
}

async function scanWifi() {
  const box = document.getElementById('scanList');
  box.textContent = 'Scanning...';
  try {
    const r = await fetch('/api/scan');
    const nets = await r.json();
    box.innerHTML = '';
    nets.forEach(n => {
      const pill = document.createElement('span');
      pill.className = 'net-pill';
      pill.textContent = `${n.ssid} (${n.rssi} dBm)`;
      pill.onclick = () => { document.getElementById('wifi_ssid').value = n.ssid; };
      box.appendChild(pill);
    });
    if (nets.length === 0) box.textContent = 'No networks found.';
  } catch (e) {
    box.textContent = 'Scan failed.';
  }
}

async function triggerRefresh() {
  await fetch('/api/refresh', {method: 'POST'});
  document.getElementById('msg').textContent = 'Triggered full e-paper display refresh!';
}

async function rebootDevice() {
  if (!confirm('Reboot ESP32 now?')) return;
  await fetch('/api/reboot', {method: 'POST'});
  document.getElementById('msg').textContent = 'Rebooting...';
}

function uploadOta() {
  const inp = document.getElementById('ota_file');
  const msg = document.getElementById('otaMsg');
  const bar = document.getElementById('otaBar');
  const fill = document.getElementById('otaFill');
  const btn = document.getElementById('otaBtn');
  if (!inp.files || inp.files.length === 0) {
    msg.textContent = 'Please select a firmware.bin file first.';
    return;
  }
  const file = inp.files[0];
  if (!file.name.toLowerCase().endsWith('.bin')) {
    if (!confirm(`"${file.name}" does not end with .bin. Upload anyway?`)) return;
  }
  if (!confirm(`Flash "${file.name}" (${(file.size / 1024).toFixed(0)} KB) and reboot?`)) return;

  btn.disabled = true;
  bar.style.display = 'block';
  fill.style.width = '0%';
  msg.textContent = 'Uploading firmware... 0%';

  const fd = new FormData();
  fd.append('firmware', file, file.name);

  const xhr = new XMLHttpRequest();
  xhr.open('POST', '/api/ota', true);
  xhr.upload.onprogress = (ev) => {
    if (ev.lengthComputable) {
      const pct = Math.min(100, Math.round((ev.loaded / ev.total) * 100));
      fill.style.width = `${pct}%`;
      msg.textContent = pct < 100 ? `Uploading firmware... ${pct}%` : 'Verifying & flashing...';
    }
  };
  xhr.onload = () => {
    let d = {};
    try { d = JSON.parse(xhr.responseText); } catch (e) {}
    if (xhr.status === 200 && d.ok) {
      fill.style.width = '100%';
      msg.textContent = d.message || 'Firmware updated! Rebooting...';
      setTimeout(waitForReboot, 3000);
    } else {
      btn.disabled = false;
      msg.textContent = `OTA failed: ${d.error || xhr.statusText || 'Unknown error'}`;
    }
  };
  xhr.onerror = () => {
    btn.disabled = false;
    msg.textContent = 'OTA upload failed (network error).';
  };
  xhr.send(fd);
}

async function waitForReboot() {
  const msg = document.getElementById('otaMsg');
  for (let i = 0; i < 20; i++) {
    try {
      const r = await fetch('/api/config', {cache: 'no-store'});
      if (r.ok) {
        location.reload();
        return;
      }
    } catch (e) {}
    msg.textContent = `Waiting for device to come back online... (${i + 1}s)`;
    await new Promise(res => setTimeout(res, 1500));
  }
  msg.textContent = 'Device rebooted — please reload this page manually.';
}

async function checkGithubOta() {
  document.getElementById('otaGhStatus').textContent = 'Checking GitHub...';
  try {
    await fetch('/api/ota/check', {method: 'POST'});
    setTimeout(loadConfig, 2500);
  } catch (e) {
    document.getElementById('otaGhStatus').textContent = 'Check request failed.';
  }
}

async function installGithubOta() {
  if (!confirm('Download and install the latest GitHub release and reboot?')) return;
  const msg = document.getElementById('otaMsg');
  const btn = document.getElementById('otaInstallBtn');
  btn.disabled = true;
  msg.textContent = 'Starting GitHub OTA download...';
  try {
    await fetch('/api/ota/install', {method: 'POST'});
    setTimeout(waitForReboot, 5000);
  } catch (e) {
    btn.disabled = false;
    msg.textContent = 'Failed to start GitHub OTA.';
  }
}

loadConfig();
</script>
</body>
</html>)rawliteral";

WebPortal::WebPortal()
    : _server(80),
      _apActive(false),
      _otaInProgress(false),
      _otaHighPerfActive(false),
      _otaCheckedMagic(false),
      _liveTempC(NAN),
      _liveTempValid(false),
      _liveHumidPct(NAN),
      _liveHumidValid(false),
      _liveSensorSource("None"),
      _liveMqttConnected(false),
      _displayDetected("Unknown"),
      _displayActive("Unknown"),
      _displayProbeSig(""),
      _otaLatestVersion(""),
      _otaUpdateAvailable(false),
      _otaReleaseUrl(""),
      _otaRemoteInProgress(false),
      _otaRemotePct(0),
      _otaRemoteError(""),
      _onConfigUpdated(nullptr),
      _onRefreshRequested(nullptr),
      _onOtaCheckRequested(nullptr),
      _onOtaInstallRequested(nullptr) {
}

void WebPortal::begin(ConfigUpdatedCallback onConfigUpdated,
                      ActionCallback onRefreshRequested,
                      bool startFallbackAp,
                      ActionCallback onOtaCheckRequested,
                      ActionCallback onOtaInstallRequested) {
    _onConfigUpdated       = onConfigUpdated;
    _onRefreshRequested    = onRefreshRequested;
    _onOtaCheckRequested   = onOtaCheckRequested;
    _onOtaInstallRequested = onOtaInstallRequested;

    uint64_t mac = ESP.getEfuseMac();
    char suffix[8];
    snprintf(suffix, sizeof(suffix), "%02X%02X",
             (uint8_t)(mac >> 32), (uint8_t)(mac >> 40));
    _apSsid = String("HA-EINK-TILE-") + suffix;

    if (startFallbackAp) {
        startApMode();
    }

    _server.on("/",            HTTP_GET,  [this]() { handleRoot(); });
    _server.on("/api/config",  HTTP_GET,  [this]() { handleGetConfig(); });
    _server.on("/api/config",  HTTP_POST, [this]() { handlePostConfig(); });
    _server.on("/api/scan",    HTTP_GET,  [this]() { handleScanWifi(); });
    _server.on("/api/refresh", HTTP_POST, [this]() { handlePostRefresh(); });
    _server.on("/api/reboot",  HTTP_POST, [this]() { handlePostReboot(); });
    _server.on("/api/ota",         HTTP_POST,
               [this]() { handlePostOtaComplete(); },
               [this]() { handlePostOtaUpload(); });
    _server.on("/api/ota/check",   HTTP_POST, [this]() { handlePostOtaCheck(); });
    _server.on("/api/ota/install", HTTP_POST, [this]() { handlePostOtaInstall(); });

    // Captive portal probe endpoints for Android, iOS/macOS, and Windows
    _server.on("/generate_204",        HTTP_GET, [this]() { handleCaptiveRedirect(); });
    _server.on("/gen_204",             HTTP_GET, [this]() { handleCaptiveRedirect(); });
    _server.on("/hotspot-detect.html", HTTP_GET, [this]() { handleCaptiveRedirect(); });
    _server.on("/ncsi.txt",            HTTP_GET, [this]() { handleCaptiveRedirect(); });
    _server.on("/connecttest.txt",     HTTP_GET, [this]() { handleCaptiveRedirect(); });
    _server.on("/redirect",            HTTP_GET, [this]() { handleCaptiveRedirect(); });
    _server.onNotFound([this]() {
        if (_apActive) {
            handleCaptiveRedirect();
        } else {
            _server.send(404, "text/plain", "Not Found");
        }
    });

    _server.begin();
    Serial.println("[HTTP] Web configuration portal listening on port 80.");
}

void WebPortal::startApMode() {
    if (_apActive) return;

    WiFi.mode(hasConfiguredWifi() ? WIFI_AP_STA : WIFI_AP);
    WiFi.softAPConfig(kApIp, kApIp, kApNetmask);
    WiFi.softAP(_apSsid.c_str());
    delay(100);

    _dnsServer.setErrorReplyCode(DNSReplyCode::NoError);
    _dnsServer.start(kDnsPort, "*", kApIp);
    _apActive = true;
    PowerMgmt::applyWifiPowerProfile(true);

    Serial.println("==================================================");
    Serial.printf("[AP] Started Setup Wi-Fi AP: %s\r\n", _apSsid.c_str());
    Serial.printf("[AP] Setup URL:              http://%s/\r\n", WiFi.softAPIP().toString().c_str());
    Serial.println("==================================================");
}

void WebPortal::stopApMode() {
    if (!_apActive) return;
    _dnsServer.stop();
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
    _apActive = false;
    PowerMgmt::applyWifiPowerProfile(false);
    Serial.println("[AP] Stopped Setup Wi-Fi AP (Station connected).");
}

void WebPortal::loop() {
    if (_apActive) {
        _dnsServer.processNextRequest();
    }
    _server.handleClient();
}

void WebPortal::updateLiveMetrics(float tempC,
                                  bool tempValid,
                                  float humidPct,
                                  bool humidValid,
                                  const char* sensorSource,
                                  bool mqttConnected) {
    _liveTempC         = tempC;
    _liveTempValid     = tempValid;
    _liveHumidPct      = humidPct;
    _liveHumidValid    = humidValid;
    _liveSensorSource  = sensorSource ? sensorSource : "None";
    _liveMqttConnected = mqttConnected;
}

void WebPortal::recordButtonEvent(const char* buttonName, const char* eventType) {
    if (!buttonName || !eventType) return;
    _lastButtonEvent = String(buttonName) + ": " + eventType;
}

void WebPortal::updateDisplayInfo(const char* detectedDisplay,
                                  const char* activeDisplay,
                                  const char* probeSignature) {
    _displayDetected = detectedDisplay ? detectedDisplay : "Unknown";
    _displayActive   = activeDisplay   ? activeDisplay   : "Unknown";
    _displayProbeSig = probeSignature  ? probeSignature  : "";
}

void WebPortal::updateOtaStatus(const char* latestVersion,
                                bool updateAvailable,
                                const char* releaseUrl,
                                bool inProgress,
                                uint8_t percentage,
                                const char* lastError) {
    _otaLatestVersion    = latestVersion ? latestVersion : "";
    _otaUpdateAvailable  = updateAvailable;
    _otaReleaseUrl       = releaseUrl ? releaseUrl : "";
    _otaRemoteInProgress = inProgress;
    _otaRemotePct        = percentage;
    _otaRemoteError      = lastError ? lastError : "";
}

void WebPortal::handleRoot() {
    _server.send_P(200, "text/html", kPortalHtml);
}

void WebPortal::handleCaptiveRedirect() {
    _server.sendHeader("Location", String("http://") + kApIp.toString() + "/", true);
    _server.send(302, "text/plain", "");
}

void WebPortal::handleGetConfig() {
    bool reveal = (_server.hasArg("reveal") && _server.arg("reveal") == "1");
    JsonDocument doc;
    JsonObject cfg = doc["config"].to<JsonObject>();
    serializeAppConfigJson(cfg, !reveal);

    JsonObject st = doc["status"].to<JsonObject>();
    st["fw_version"]       = FW_VERSION;
    st["latest_version"]   = _otaLatestVersion;
    st["update_available"] = _otaUpdateAvailable;
    st["release_url"]      = _otaReleaseUrl;
    st["ota_in_progress"]  = _otaInProgress || _otaRemoteInProgress;
    st["ota_percentage"]   = _otaRemotePct;
    if (_otaRemoteError.length() > 0) {
        st["ota_error"] = _otaRemoteError;
    }
    bool wfConn            = (WiFi.status() == WL_CONNECTED);
    st["wifi_connected"] = wfConn;
    st["ip"]             = wfConn ? WiFi.localIP().toString() : "";
    st["rssi"]           = wfConn ? WiFi.RSSI() : 0;
    st["cpu_mhz"]        = getCpuFrequencyMhz();
    st["display_detected"] = _displayDetected;
    st["display_active"]   = _displayActive;
    if (_displayProbeSig.length() > 0) {
        st["display_probe"] = _displayProbeSig;
    }
    st["ap_active"]      = _apActive;
    st["ap_ssid"]        = _apSsid;
    st["mqtt_connected"] = _liveMqttConnected;
    st["sensor_valid"]   = _liveTempValid;
    st["temp_valid"]     = _liveTempValid;
    st["humid_valid"]    = _liveHumidValid;
    st["sensor_source"]  = _liveSensorSource;
    st["temperature_c"]  = _liveTempC;
    st["humidity_pct"]   = _liveHumidPct;
    if (_lastButtonEvent.length() > 0) {
        st["last_button"] = _lastButtonEvent;
    }

    String out;
    serializeJson(doc, out);
    _server.send(200, "application/json", out);
}

void WebPortal::handlePostConfig() {
    if (!_server.hasArg("plain")) {
        _server.send(400, "application/json", "{\"error\":\"Missing JSON body\"}");
        return;
    }

    JsonDocument inDoc;
    DeserializationError err = deserializeJson(inDoc, _server.arg("plain"));
    if (err) {
        _server.send(400, "application/json", String("{\"error\":\"") + err.c_str() + "\"}");
        return;
    }

    bool wifiChanged = false, mqttChanged = false;
    String valErr;
    updateAppConfigFromJson(inDoc.as<JsonObjectConst>(), wifiChanged, mqttChanged, &valErr);
    if (valErr.length() > 0) {
        JsonDocument errDoc;
        errDoc["ok"]    = false;
        errDoc["error"] = valErr;
        String errOut;
        serializeJson(errDoc, errOut);
        _server.send(400, "application/json", errOut);
        return;
    }
    saveAppConfig();

    JsonDocument outDoc;
    outDoc["ok"]      = true;
    outDoc["message"] = wifiChanged
                            ? "Saved to NVS! Reconnecting Wi-Fi..."
                            : "Saved to NVS!";
    serializeAppConfigJson(outDoc["config"].to<JsonObject>(), true);

    String out;
    serializeJson(outDoc, out);
    _server.send(200, "application/json", out);

    if (_onConfigUpdated) {
        _onConfigUpdated(wifiChanged, mqttChanged);
    }
}

void WebPortal::handleScanWifi() {
    int n = WiFi.scanNetworks(false, false);
    JsonDocument doc;
    JsonArray arr = doc.to<JsonArray>();
    for (int i = 0; i < n; i++) {
        String ssid = WiFi.SSID(i);
        if (ssid.length() == 0) continue;
        JsonObject o = arr.add<JsonObject>();
        o["ssid"] = ssid;
        o["rssi"] = WiFi.RSSI(i);
        o["open"] = (WiFi.encryptionType(i) == WIFI_AUTH_OPEN);
    }
    WiFi.scanDelete();

    String out;
    serializeJson(doc, out);
    _server.send(200, "application/json", out);
}

void WebPortal::handlePostRefresh() {
    if (_onRefreshRequested) {
        _onRefreshRequested();
    }
    _server.send(200, "application/json", "{\"ok\":true}");
}

void WebPortal::handlePostReboot() {
    _server.send(200, "application/json", "{\"ok\":true}");
    delay(200);
    ESP.restart();
}

void WebPortal::handlePostOtaUpload() {
    HTTPUpload& upload = _server.upload();

    if (upload.status == UPLOAD_FILE_START) {
        _otaInProgress   = true;
        if (!_otaHighPerfActive) {
            _otaHighPerfActive = true;
            PowerMgmt::beginHighPerf("Web OTA upload");
        }
        _otaCheckedMagic = false;
        _otaError        = "";
        Serial.printf("[OTA] Receiving firmware upload: %s\r\n", upload.filename.c_str());
        if (!Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)) {
            _otaError = Update.errorString();
            Serial.printf("[OTA] Update.begin failed: %s\r\n", _otaError.c_str());
        }
    } else if (upload.status == UPLOAD_FILE_WRITE) {
        if (_otaError.length() > 0) return;
        if (!_otaCheckedMagic && upload.currentSize > 0) {
            _otaCheckedMagic = true;
            if (upload.buf[0] != 0xE9) {
                _otaError = "Invalid ESP32 firmware image (missing 0xE9 magic byte)";
                Serial.printf("[OTA] Rejected upload: %s\r\n", _otaError.c_str());
                Update.abort();
                return;
            }
        }
        size_t written = Update.write(upload.buf, upload.currentSize);
        if (written != upload.currentSize) {
            _otaError = Update.errorString();
            Serial.printf("[OTA] Update.write failed (%u/%u): %s\r\n",
                          (unsigned)written, (unsigned)upload.currentSize, _otaError.c_str());
            Update.abort();
        }
    } else if (upload.status == UPLOAD_FILE_END) {
        if (_otaError.length() == 0) {
            if (!Update.end(true)) {
                _otaError = Update.errorString();
                Serial.printf("[OTA] Update.end failed: %s\r\n", _otaError.c_str());
            } else {
                Serial.printf("[OTA] Firmware upload complete (%u bytes)!\r\n",
                              (unsigned)upload.totalSize);
            }
        }
        _otaInProgress = false;
        if (_otaHighPerfActive) {
            _otaHighPerfActive = false;
            PowerMgmt::endHighPerf();
        }
    } else if (upload.status == UPLOAD_FILE_ABORTED) {
        Update.abort();
        _otaInProgress = false;
        if (_otaHighPerfActive) {
            _otaHighPerfActive = false;
            PowerMgmt::endHighPerf();
        }
        _otaError      = "Upload aborted";
        Serial.println("[OTA] Upload aborted by client.");
    }
}

void WebPortal::handlePostOtaComplete() {
    _otaInProgress = false;
    if (_otaHighPerfActive) {
        _otaHighPerfActive = false;
        PowerMgmt::endHighPerf();
    }
    if (_otaError.length() == 0 && Update.isFinished() && !Update.hasError()) {
        _server.sendHeader("Connection", "close");
        _server.send(200, "application/json",
                     "{\"ok\":true,\"message\":\"Firmware updated! Rebooting...\"}");
        delay(300);
        ESP.restart();
    } else {
        String errMsg = (_otaError.length() > 0) ? _otaError : String(Update.errorString());
        if (errMsg.length() == 0) errMsg = "No firmware data received";
        JsonDocument doc;
        doc["ok"]    = false;
        doc["error"] = errMsg;
        String out;
        serializeJson(doc, out);
        _server.sendHeader("Connection", "close");
        _server.send(400, "application/json", out);
    }
}

void WebPortal::handlePostOtaCheck() {
    if (_onOtaCheckRequested) {
        _onOtaCheckRequested();
    }
    _server.send(200, "application/json", "{\"ok\":true}");
}

void WebPortal::handlePostOtaInstall() {
    if (_onOtaInstallRequested) {
        _onOtaInstallRequested();
    }
    _server.send(200, "application/json", "{\"ok\":true}");
}
