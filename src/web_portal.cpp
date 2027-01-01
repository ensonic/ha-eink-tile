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
<title>HA E-Ink Tile</title>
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
  .wrap { max-width: 720px; margin: 0 auto; }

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
    overflow: hidden;
    text-overflow: ellipsis;
    flex: 1 1 auto;
  }
  .tb-ver {
    margin-left: 8px;
    font-size: 0.74rem;
    font-weight: 700;
    opacity: 0.92;
    background: rgba(255, 255, 255, 0.18);
    padding: 2px 6px;
    border-radius: 2px;
    letter-spacing: 0.03em;
    flex-shrink: 0;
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

  /* Tab Bar */
  .tabs {
    display: flex;
    background: var(--paper-bg);
    border-bottom: 1.5px solid var(--black);
    user-select: none;
  }
  .tab-btn {
    flex: 1 1 0;
    background: transparent;
    color: var(--gray-dk);
    border: none;
    border-right: 1px solid var(--gray-lt);
    border-top: 3px solid transparent;
    border-radius: 0;
    padding: 10px 12px;
    font-size: 0.84rem;
    font-weight: 800;
    text-transform: uppercase;
    letter-spacing: 0.07em;
    cursor: pointer;
    display: flex;
    align-items: center;
    justify-content: center;
    gap: 6px;
  }
  .tab-btn:last-child { border-right: none; }
  .tab-btn:hover { background: var(--paper); color: var(--black); }
  .tab-btn.active {
    background: var(--paper);
    color: var(--black);
    border-top-color: var(--red);
    box-shadow: inset 0 -2px 0 var(--paper);
  }
  .tab-dot {
    width: 8px;
    height: 8px;
    border-radius: 50%;
    background: var(--red);
    display: none;
  }
  .tab-dot.on { display: inline-block; }

  .win-body { padding: 14px; }
  .tab-panel { display: none; }
  .tab-panel.active { display: block; }

  /* Cards & Layout */
  .card {
    background: var(--surface);
    border: 1px solid var(--gray-lt);
    padding: 12px 14px;
    margin-bottom: 12px;
  }
  .card:last-child { margin-bottom: 0; }
  .card h2 {
    font-size: 0.8rem;
    font-weight: 800;
    text-transform: uppercase;
    letter-spacing: 0.07em;
    margin: 0 0 10px 0;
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
    flex-shrink: 0;
  }
  .h2-tag {
    margin-left: auto;
    font-size: 0.72rem;
    font-weight: 700;
    color: var(--gray-dk);
    background: var(--paper);
    border: 1px solid var(--gray-lt);
    padding: 1px 6px;
    border-radius: 2px;
    letter-spacing: 0.03em;
  }

  /* Live Tab Sensor Cards + SVG Sparklines */
  .live-grid {
    display: grid;
    grid-template-columns: 1fr 1fr;
    gap: 12px;
    margin-bottom: 12px;
  }
  .live-grid .card { margin-bottom: 0; display: flex; flex-direction: column; }
  .metric-top {
    display: flex;
    align-items: baseline;
    justify-content: space-between;
    gap: 8px;
    margin-bottom: 8px;
  }
  .metric-val {
    font-size: 2.0rem;
    font-weight: 800;
    color: var(--black);
    line-height: 1.05;
    letter-spacing: -0.02em;
  }
  .metric-unit {
    font-size: 1.05rem;
    font-weight: 700;
    color: var(--gray-dk);
    margin-left: 2px;
  }
  .pill {
    font-size: 0.74rem;
    font-weight: 700;
    padding: 2px 7px;
    border-radius: 2px;
    background: var(--paper);
    border: 1px solid var(--gray-lt);
    color: var(--gray-dk);
    white-space: nowrap;
  }
  .pill.err {
    background: var(--red-lt);
    border-color: var(--red-pink);
    color: var(--red-dk);
  }
  .spark-box {
    width: 100%;
    height: 64px;
    background: var(--paper);
    border: 1px solid var(--gray-lt);
    border-radius: 2px;
    overflow: hidden;
    display: flex;
    align-items: center;
    justify-content: center;
  }
  .spark-box svg { width: 100%; height: 100%; display: block; }
  .spark-empty {
    font-size: 0.78rem;
    color: var(--gray-md);
    font-style: italic;
  }
  .metric-foot {
    margin-top: 6px;
    font-size: 0.76rem;
    color: var(--gray-dk);
    display: flex;
    justify-content: space-between;
    gap: 8px;
  }

  .kv-grid {
    display: grid;
    grid-template-columns: 1fr 1fr;
    gap: 8px 16px;
    font-size: 0.84rem;
  }
  .kv-item {
    display: flex;
    flex-direction: column;
    border-left: 2px solid var(--gray-lt);
    padding-left: 8px;
  }
  .kv-k {
    font-size: 0.7rem;
    font-weight: 700;
    text-transform: uppercase;
    letter-spacing: 0.06em;
    color: var(--gray-md);
  }
  .kv-v {
    font-weight: 600;
    color: var(--black);
    margin-top: 1px;
    word-break: break-word;
  }
  .badge-err { color: var(--red); font-weight: 700; }

  /* Form Controls */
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

  @media (max-width: 560px) {
    .grid2, .live-grid, .kv-grid { grid-template-columns: 1fr; }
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
  button:disabled { opacity: 0.55; cursor: not-allowed; }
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

  .status-msg {
    display: inline-block;
    margin-top: 10px;
    font-size: 0.86rem;
    font-weight: 700;
    color: var(--red-dk);
    background: var(--red-lt);
    padding: 4px 10px;
    border-left: 3px solid var(--red);
  }
  .status-msg:empty { display: none; }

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
    <div class="tb-red"><span id="hdrTitle">HA E-Ink Tile</span><span class="tb-ver" id="hdrVer"></span></div>
    <svg class="tb-slashes" viewBox="0 0 42 42" preserveAspectRatio="none" aria-hidden="true">
      <polygon points="0,0 10,0 0,42" fill="#c61e1e"/>
      <polygon points="14,0 24,0 14,42 4,42" fill="#c61e1e"/>
      <polygon points="29,0 35,0 25,42 19,42" fill="#c61e1e"/>
      <polygon points="40,0 42,0 32,42 30,42" fill="#c61e1e"/>
    </svg>
    <div class="tb-clock" id="hdrClock">--:--</div>
  </div>

  <div class="win">
    <div class="tabs" role="tablist">
      <button type="button" class="tab-btn active" id="tabBtn-live" role="tab" onclick="switchTab('live')">Live</button>
      <button type="button" class="tab-btn" id="tabBtn-settings" role="tab" onclick="switchTab('settings')">Settings</button>
      <button type="button" class="tab-btn" id="tabBtn-updates" role="tab" onclick="switchTab('updates')">Updates<span class="tab-dot" id="updDot"></span></button>
    </div>

    <div class="win-body">
      <!-- ==================== TAB 1: LIVE ==================== -->
      <div class="tab-panel active" id="tab-live">
        <div class="live-grid">
          <div class="card">
            <h2>Temperature <span class="h2-tag" id="tempWinTag">1h</span></h2>
            <div class="metric-top">
              <div class="metric-val" id="liveTemp">--.-<span class="metric-unit">&deg;C</span></div>
              <span class="pill" id="liveSensorSrc">--</span>
            </div>
            <div class="spark-box" id="tempSpark"><span class="spark-empty">Loading history...</span></div>
            <div class="metric-foot">
              <span id="tempRange">Min -- &middot; Max --</span>
              <span id="tempPts">-- pts</span>
            </div>
          </div>

          <div class="card">
            <h2>Humidity <span class="h2-tag" id="humWinTag">1h</span></h2>
            <div class="metric-top">
              <div class="metric-val" id="liveHum">--<span class="metric-unit">%</span></div>
              <span class="pill" id="liveMood" style="display:none;"></span>
            </div>
            <div class="spark-box" id="humSpark"><span class="spark-empty">Loading history...</span></div>
            <div class="metric-foot">
              <span id="humRange">Min -- &middot; Max --</span>
              <span id="humPts">-- pts</span>
            </div>
          </div>
        </div>

        <div class="card">
          <h2>Connectivity &amp; Hardware</h2>
          <div class="kv-grid">
            <div class="kv-item"><span class="kv-k">Wi-Fi</span><span class="kv-v" id="kvWifi">Loading...</span></div>
            <div class="kv-item"><span class="kv-k">Home Assistant MQTT</span><span class="kv-v" id="kvMqtt">--</span></div>
            <div class="kv-item"><span class="kv-k">Display Panel</span><span class="kv-v" id="kvDisplay">--</span></div>
            <div class="kv-item"><span class="kv-k">Active Sensor</span><span class="kv-v" id="kvSensor">--</span></div>
            <div class="kv-item"><span class="kv-k">System</span><span class="kv-v" id="kvSys">--</span></div>
            <div class="kv-item"><span class="kv-k">Last Button Event</span><span class="kv-v" id="kvBtn">None</span></div>
          </div>
        </div>

        <div class="btns">
          <button type="button" class="sec" onclick="refreshLive()">Refresh Now</button>
          <button type="button" onclick="triggerRefresh('liveMsg')">Full E-Paper Refresh</button>
          <button type="button" class="red" onclick="rebootDevice('liveMsg')">Reboot ESP32</button>
        </div>
        <div id="liveMsg" class="status-msg"></div>
      </div>

      <!-- ==================== TAB 2: SETTINGS ==================== -->
      <div class="tab-panel" id="tab-settings">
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
          <h2>Sensor, Calibration &amp; Sparklines</h2>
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
              <label>Temperature Sparkline History</label>
              <select id="temp_history_min">
                <option value="0">Off</option>
                <option value="60">1 hour (1 min / sample)</option>
                <option value="180">3 hours (3 min / sample)</option>
                <option value="360">6 hours (6 min / sample)</option>
                <option value="720">12 hours (12 min / sample)</option>
                <option value="1440">24 hours (24 min / sample)</option>
              </select>
            </div>
          </div>
          <div class="grid2">
            <div class="row">
              <label>Humidity Offset (% RH)</label>
              <input type="number" step="0.5" id="humid_offset_pct" value="0.0">
            </div>
            <div class="row">
              <label>Humidity Sparkline History</label>
              <select id="humid_history_min">
                <option value="0">Off</option>
                <option value="60">1 hour (1 min / sample)</option>
                <option value="180">3 hours (3 min / sample)</option>
                <option value="360">6 hours (6 min / sample)</option>
                <option value="720">12 hours (12 min / sample)</option>
                <option value="1440">24 hours (24 min / sample)</option>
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
              <label>Button 1 GPIO</label>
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
        </div>
        <div id="msg" class="status-msg"></div>
      </div>

      <!-- ==================== TAB 3: UPDATES ==================== -->
      <div class="tab-panel" id="tab-updates">
        <div class="card">
          <h2>GitHub Releases (OTA)</h2>
          <div class="kv-grid" style="margin-bottom:10px;">
            <div class="kv-item"><span class="kv-k">Installed Firmware</span><span class="kv-v" id="otaCurVer">v--</span></div>
            <div class="kv-item"><span class="kv-k">Release Status</span><span class="kv-v" id="otaGhStatus">Checking...</span></div>
          </div>
          <div class="btns" style="margin-top:0;">
            <button type="button" class="sec" onclick="checkGithubOta()">Check Updates</button>
            <button type="button" id="otaInstallBtn" class="red" style="display:none;" onclick="installGithubOta()">Install Update</button>
          </div>
        </div>

        <div class="card">
          <h2>Manual Firmware Upload</h2>
          <div class="row">
            <label>Upload compiled <code>firmware.bin</code> (preserves all NVS settings)</label>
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
const NUM_FIELDS   = new Set(['mqtt_port','temp_offset_c','humid_offset_pct','temp_history_min','humid_history_min', ...BTN_GPIO_IDS]);
const fields = ['device_name','hostname','locale','display_type','flip_display','sensor_type','wifi_ssid','wifi_password',
                'mqtt_host','mqtt_port','mqtt_user','mqtt_password','temp_offset_c','humid_offset_pct',
                'temp_history_min','humid_history_min',
                'button_mode','btn1_gpio','btn1_name','btn2_gpio','btn2_name','btn3_gpio','btn3_name','btn4_gpio','btn4_name'];

let activeTab = 'live';
let initialTabPicked = false;

function switchTab(name, updateHash = true) {
  if (!['live', 'settings', 'updates'].includes(name)) name = 'live';
  activeTab = name;
  ['live', 'settings', 'updates'].forEach(t => {
    document.getElementById(`tab-${t}`).classList.toggle('active', t === name);
    document.getElementById(`tabBtn-${t}`).classList.toggle('active', t === name);
  });
  if (updateHash) history.replaceState(null, '', `#${name}`);
  if (name === 'live') loadHistory();
}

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

function fmtWindow(min) {
  if (!min || min <= 0) return 'Off';
  return (min >= 60 && min % 60 === 0) ? `${min / 60}h` : `${min}m`;
}

function fmtUptime(sec) {
  if (!sec || sec < 0) return '--';
  const d = Math.floor(sec / 86400);
  const h = Math.floor((sec % 86400) / 3600);
  const m = Math.floor((sec % 3600) / 60);
  if (d > 0) return `${d}d ${h}h`;
  if (h > 0) return `${h}h ${m}m`;
  return `${m}m`;
}

function renderSvgSparkline(containerId, rangeId, ptsId, tagId, series, capacity, unit, decimals, sensorAvailable) {
  const box = document.getElementById(containerId);
  const rng = document.getElementById(rangeId);
  const pts = document.getElementById(ptsId);
  const tag = document.getElementById(tagId);
  const win = series ? Number(series.window_min || 0) : 0;
  if (tag) tag.textContent = fmtWindow(win);

  if (!sensorAvailable) {
    box.innerHTML = '<span class="spark-empty">Sensor unavailable</span>';
    rng.textContent = 'Min -- \u00b7 Max --';
    pts.textContent = '--';
    return;
  }
  if (win === 0) {
    box.innerHTML = '<span class="spark-empty">Sparkline disabled in Settings</span>';
    rng.textContent = 'Disabled';
    pts.textContent = '0 pts';
    return;
  }
  const vals = (series && Array.isArray(series.values)) ? series.values : [];
  const valid = vals.filter(v => v !== null && v !== undefined && !Number.isNaN(Number(v))).map(Number);
  if (valid.length === 0) {
    box.innerHTML = '<span class="spark-empty">Collecting samples...</span>';
    rng.textContent = 'Min -- \u00b7 Max --';
    pts.textContent = '0 pts';
    return;
  }

  const minV = Math.min(...valid);
  const maxV = Math.max(...valid);
  const minSpan = Number((series && series.min_span) || 2.0);
  let lo = minV, hi = maxV;
  if (hi - lo < minSpan) {
    const mid = 0.5 * (lo + hi);
    lo = mid - 0.5 * minSpan;
    hi = mid + 0.5 * minSpan;
  }

  const W = 260, H = 64, padL = 6, padR = 8, padT = 8, padB = 8;
  const plotW = W - padL - padR;
  const plotH = H - padT - padB;
  const cap   = Math.max(2, Number(capacity || 60));
  const stepX = plotW / (cap - 1);
  const xRight = W - padR;

  let segments = [];
  let curSeg = [];
  let firstPt = null;
  let lastPt = null;
  for (let i = 0; i < vals.length; i++) {
    const raw = vals[i];
    if (raw === null || raw === undefined || Number.isNaN(Number(raw))) {
      if (curSeg.length > 0) { segments.push(curSeg); curSeg = []; }
      continue;
    }
    const v   = Number(raw);
    const age = (vals.length - 1) - i;
    const x   = xRight - age * stepX;
    const y   = padT + (1 - (v - lo) / (hi - lo)) * plotH;
    const pt  = [x, y];
    if (!firstPt) firstPt = pt;
    curSeg.push(pt);
    lastPt = pt;
  }
  if (curSeg.length > 0) segments.push(curSeg);

  let paths = '';
  // Subtle horizontal mid-line guide
  const midY = (padT + plotH * 0.5).toFixed(1);
  paths += `<line x1="${padL}" y1="${midY}" x2="${W - padR}" y2="${midY}" stroke="#d5d4ce" stroke-width="1" stroke-dasharray="3,3"/>`;

  // Subtle dotted lead-in at first sample's height for unfilled left span after boot
  if (firstPt && firstPt[0] > padL + 4) {
    const fy = firstPt[1].toFixed(1);
    paths += `<line x1="${padL}" y1="${fy}" x2="${(firstPt[0] - 3).toFixed(1)}" y2="${fy}" stroke="#8c8b85" stroke-width="1.5" stroke-dasharray="2,4"/>`;
  }

  segments.forEach(seg => {
    if (seg.length >= 2) {
      const d = seg.map((p, idx) => `${idx === 0 ? 'M' : 'L'}${p[0].toFixed(1)},${p[1].toFixed(1)}`).join(' ');
      const area = `${d} L${seg[seg.length - 1][0].toFixed(1)},${(H - padB).toFixed(1)} L${seg[0][0].toFixed(1)},${(H - padB).toFixed(1)} Z`;
      paths += `<path d="${area}" fill="rgba(22,22,22,0.07)"/>`;
      paths += `<path d="${d}" fill="none" stroke="#161616" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>`;
    }
  });
  if (lastPt) {
    paths += `<circle cx="${lastPt[0].toFixed(1)}" cy="${lastPt[1].toFixed(1)}" r="3.2" fill="#c61e1e"/>`;
  }

  box.innerHTML = `<svg viewBox="0 0 ${W} ${H}" preserveAspectRatio="none">${paths}</svg>`;
  rng.textContent = `Min ${minV.toFixed(decimals)} ${unit} \u00b7 Max ${maxV.toFixed(decimals)} ${unit}`;
  pts.textContent = `${valid.length}/${cap} pts`;
}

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

let lastStatus = {};

async function loadConfig(populateForm = true) {
  try {
    const r = await fetch('/api/config', {cache: 'no-store'});
    const d = await r.json();
    if (populateForm && d.config) {
      if (d.config.button_mode !== undefined) {
        document.getElementById('button_mode').value = String(d.config.button_mode);
      }
      rebuildButtonPinOptions(BTN_GPIO_IDS.map(k => d.config[k] !== undefined ? d.config[k] : -1));
      fields.forEach(k => {
        const el = document.getElementById(k);
        if (el && d.config[k] !== undefined) el.value = String(d.config[k]);
      });
      syncButtonPinOptions();
    }
    updateStatus(d);
    if (!initialTabPicked) {
      initialTabPicked = true;
      const hash = (location.hash || '').replace('#', '');
      if (['live', 'settings', 'updates'].includes(hash)) {
        switchTab(hash, false);
      } else if (d.status && d.status.ap_active && !d.status.wifi_connected) {
        switchTab('settings', false);
      } else {
        switchTab('live', false);
      }
    }
  } catch (e) {}
}

async function loadHistory() {
  try {
    const r = await fetch('/api/history', {cache: 'no-store'});
    const h = await r.json();
    renderSvgSparkline('tempSpark', 'tempRange', 'tempPts', 'tempWinTag', h.temp, h.capacity, '\u00b0C', 1, !!lastStatus.temp_valid);
    renderSvgSparkline('humSpark',  'humRange',  'humPts',  'humWinTag',  h.humid, h.capacity, '%', 0, !!lastStatus.humid_valid);
  } catch (e) {}
}

async function refreshLive() {
  await loadConfig(false);
  await loadHistory();
}

function updateStatus(d) {
  const s = d.status || {};
  const c = d.config || {};
  lastStatus = s;

  if (c.device_name) {
    document.getElementById('hdrTitle').textContent = c.device_name;
    document.title = c.device_name;
  }
  if (s.fw_version) {
    document.getElementById('hdrVer').textContent = `v${s.fw_version}`;
    document.getElementById('otaCurVer').textContent = `v${s.fw_version}`;
  }

  const updDot = document.getElementById('updDot');
  if (updDot) updDot.classList.toggle('on', !!s.update_available);

  const ghEl = document.getElementById('otaGhStatus');
  const instBtn = document.getElementById('otaInstallBtn');
  if (ghEl && instBtn) {
    if (s.ota_in_progress) {
      ghEl.innerHTML = `<span class="badge-err">Installing v${s.latest_version || ''}... (${s.ota_percentage || 0}%)</span>`;
      instBtn.style.display = 'none';
    } else if (s.update_available && s.latest_version) {
      const link = s.release_url ? ` (<a href="${s.release_url}" target="_blank" rel="noopener">release notes</a>)` : '';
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

  // Live sensor readings
  const srcLabel = (s.sensor_source && s.sensor_source !== 'None') ? s.sensor_source : 'No Sensor';
  document.getElementById('liveSensorSrc').textContent = srcLabel;
  if (s.temp_valid) {
    document.getElementById('liveTemp').innerHTML =
      `${Number(s.temperature_c).toFixed(1)}<span class="metric-unit">&deg;C</span>`;
  } else {
    document.getElementById('liveTemp').innerHTML = `<span class="badge-err">N/A</span>`;
  }

  const moodEl = document.getElementById('liveMood');
  if (s.humid_valid) {
    const hv = Number(s.humidity_pct);
    document.getElementById('liveHum').innerHTML = `${hv.toFixed(0)}<span class="metric-unit">%</span>`;
    moodEl.style.display = '';
    if (hv >= 40 && hv <= 60) {
      moodEl.textContent = 'Comfort';
      moodEl.className = 'pill';
    } else if (hv < 30) {
      moodEl.textContent = 'Too Dry';
      moodEl.className = 'pill err';
    } else if (hv > 65) {
      moodEl.textContent = 'Too Humid';
      moodEl.className = 'pill err';
    } else {
      moodEl.textContent = hv < 40 ? 'Slightly Dry' : 'Slightly Humid';
      moodEl.className = 'pill';
    }
  } else {
    document.getElementById('liveHum').innerHTML = `N/A`;
    moodEl.style.display = 'none';
  }

  const autoOpt = document.getElementById('display_type_auto_opt');
  if (autoOpt) {
    autoOpt.textContent = (s.display_detected && s.display_detected !== 'Unknown')
      ? `Auto-Detect (${s.display_detected})`
      : 'Auto-Detect';
  }

  document.getElementById('kvWifi').innerHTML = s.wifi_connected
    ? `${s.ip} (${s.rssi} dBm)`
    : `<span class="badge-err">AP: ${s.ap_ssid} (192.168.4.1)</span>`;
  document.getElementById('kvMqtt').innerHTML = s.mqtt_connected
    ? `Connected`
    : `<span class="badge-err">Disconnected</span>`;
  document.getElementById('kvDisplay').textContent = s.display_active || 'Unknown';
  document.getElementById('kvSensor').textContent = srcLabel;
  const heapKb = s.free_heap ? `${Math.round(s.free_heap / 1024)} KB free` : '';
  const cpuStr = s.cpu_mhz ? `${s.cpu_mhz} MHz` : '';
  const upStr  = (s.uptime_s !== undefined) ? `up ${fmtUptime(s.uptime_s)}` : '';
  document.getElementById('kvSys').textContent = [cpuStr, upStr, heapKb].filter(Boolean).join(' \u00b7 ') || '--';
  document.getElementById('kvBtn').textContent = s.last_button || 'None';
}

async function saveConfig() {
  const payload = {};
  fields.forEach(k => {
    const el = document.getElementById(k);
    if (!el) return;
    if (k === 'flip_display') payload[k] = (el.value === 'true');
    else payload[k] = NUM_FIELDS.has(k) ? Number(el.value) : el.value;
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
    if (r.ok) setTimeout(() => { loadConfig(true); loadHistory(); }, 800);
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

async function triggerRefresh(msgId) {
  await fetch('/api/refresh', {method: 'POST'});
  const el = document.getElementById(msgId || 'liveMsg');
  if (el) el.textContent = 'Triggered full e-paper display refresh!';
}

async function rebootDevice(msgId) {
  if (!confirm('Reboot ESP32 now?')) return;
  await fetch('/api/reboot', {method: 'POST'});
  const el = document.getElementById(msgId || 'liveMsg');
  if (el) el.textContent = 'Rebooting...';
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
    setTimeout(() => loadConfig(false), 2500);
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

loadConfig(true).then(() => {
  if (activeTab === 'live') loadHistory();
});

// Auto-refresh live metrics & SVG sparklines every 20 s while viewing the Live tab
setInterval(() => {
  if (activeTab === 'live' && !document.hidden) {
    refreshLive();
  }
}, 20000);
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
      _tempHistory(nullptr),
      _humidHistory(nullptr),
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
    _server.on("/api/history", HTTP_GET,  [this]() { handleGetHistory(); });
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

void WebPortal::setHistorySources(const SparklineHistory* tempHistory,
                                  const SparklineHistory* humidHistory) {
    _tempHistory  = tempHistory;
    _humidHistory = humidHistory;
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
    st["wifi_connected"]   = wfConn;
    st["ip"]               = wfConn ? WiFi.localIP().toString() : "";
    st["rssi"]             = wfConn ? WiFi.RSSI() : 0;
    st["cpu_mhz"]          = getCpuFrequencyMhz();
    st["uptime_s"]         = (uint32_t)(millis() / 1000UL);
    st["free_heap"]        = ESP.getFreeHeap();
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

static void serializeSparklineHistory(JsonObject dst, const SparklineHistory* hist, float minSpan) {
    dst["window_min"] = hist ? hist->windowMinutes : 0;
    dst["min_span"]   = minSpan;
    JsonArray vals = dst["values"].to<JsonArray>();
    if (!hist || hist->windowMinutes == 0) return;
    for (uint8_t i = 0; i < hist->count; i++) {
        int16_t raw = hist->at(i);
        if (raw == kSparklineInvalid) {
            vals.add(nullptr);
        } else {
            char buf[12];
            snprintf(buf, sizeof(buf), "%.1f", (float)raw / 10.0f);
            vals.add(serialized(String(buf)));
        }
    }
}

void WebPortal::handleGetHistory() {
    JsonDocument doc;
    doc["capacity"] = kSparklineCapacity;
    serializeSparklineHistory(doc["temp"].to<JsonObject>(),  _tempHistory,  2.0f);
    serializeSparklineHistory(doc["humid"].to<JsonObject>(), _humidHistory, 10.0f);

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
