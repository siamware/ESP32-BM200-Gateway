#pragma once
/*
 * Built-in portal for ESP32-BM200.
 *
 * GET  /                 dashboard (or redirects to /settings before setup)
 * GET  /settings         configuration form
 * GET  /api/status       safe live status for the dashboard
 * GET  /api/config       editable non-secret configuration only
 * POST /save             save configuration then restart
 * POST /test-tg          send a Telegram test message
 * POST /restart          restart the ESP32
 * POST /factory          clear NVS after a deliberate confirmation in the UI
 */
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <ArduinoJson.h>

#include "ble_handler.h"
#include "config.h"
#include "telegram.h"

static String webArg(WebServer& srv, const char* name,
                     const String& fallback = "") {
  return srv.hasArg(name) ? srv.arg(name) : fallback;
}

static bool isValidMacAddress(const String& mac) {
  if (mac.length() != 17) return false;
  for (uint8_t i = 0; i < 17; ++i) {
    if (i % 3 == 2) {
      if (mac[i] != ':') return false;
    } else if (!isxdigit(static_cast<unsigned char>(mac[i]))) {
      return false;
    }
  }
  return true;
}

static bool hasInitialConfig(const AppConfig& cfg) {
  return strlen(cfg.wifiSSID) > 0 && strlen(cfg.bm6MAC) > 0;
}

static const char PORTAL_PAGE[] PROGMEM = R"rawhtml(
<!doctype html>
<html lang="th">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width,initial-scale=1">
  <title>BM200 Gateway</title>
  <style>
    :root{--bg:#0d1117;--card:#161b22;--border:#30363d;--input:#21262d;--text:#e6edf3;--muted:#8b949e;--blue:#3b82f6;--purple:#8b5cf6;--green:#22c55e;--yellow:#f59e0b;--red:#ef4444}
    *{box-sizing:border-box} body{margin:0;min-height:100vh;padding:16px;background:var(--bg);color:var(--text);font-family:system-ui,'Segoe UI',sans-serif}
    .shell{max-width:780px;margin:auto}.header{display:flex;gap:14px;align-items:center;padding:21px;border-radius:16px;background:linear-gradient(135deg,var(--blue),var(--purple));box-shadow:0 8px 32px #3b82f64d}.header i{font-size:2.4rem;font-style:normal}.header h1{font-size:1.3rem;margin:0}.header p{margin:4px 0 0;font-size:.85rem;opacity:.85}
    .view{margin-top:18px}.card{background:var(--card);border:1px solid var(--border);border-radius:13px;margin-bottom:14px;padding:18px}.title{font-size:.78rem;letter-spacing:.07em;text-transform:uppercase;color:var(--muted);margin-bottom:8px}.grid{display:grid;gap:12px;grid-template-columns:repeat(2,minmax(0,1fr))}.metric{padding:16px;background:#ffffff08;border-radius:10px}.metric .value{font-size:1.65rem;font-weight:700;font-variant-numeric:tabular-nums}.blue{color:#38bdf8}.orange{color:#fb923c}.green{color:var(--green)}
    .status{display:flex;flex-wrap:wrap;gap:8px}.badge{border:1px solid var(--border);border-radius:99px;padding:6px 10px;font-size:.8rem}.ok{color:var(--green);border-color:#22c55e66;background:#22c55e1a}.bad{color:var(--red);border-color:#ef444466;background:#ef44441a}.warn{color:var(--yellow);border-color:#f59e0b66;background:#f59e0b1a}
    .actions{display:flex;flex-wrap:wrap;gap:10px}.btn{display:inline-flex;align-items:center;justify-content:center;min-height:42px;padding:10px 16px;border:0;border-radius:9px;font:600 .9rem inherit;text-decoration:none;cursor:pointer}.primary{color:#fff;background:linear-gradient(135deg,var(--blue),var(--purple))}.secondary{color:var(--text);background:var(--input);border:1px solid var(--border)}.danger{color:var(--red);background:#ef44441a;border:1px solid #ef444466}.hidden{display:none!important}
    .section{padding:0;overflow:hidden}.section h2{font-size:.98rem;margin:0;padding:14px 18px;border-bottom:1px solid var(--border);background:#ffffff05}.section-body{padding:18px;display:grid;gap:13px}.form-grid{display:grid;gap:13px}@media(min-width:620px){.form-grid.two{grid-template-columns:1fr 1fr}.grid{grid-template-columns:repeat(4,minmax(0,1fr))}}
    label{display:grid;gap:6px;font-size:.84rem;color:var(--muted)}input{width:100%;padding:11px 12px;border:1px solid var(--border);border-radius:8px;background:var(--input);color:var(--text);font:inherit}input:focus{outline:2px solid #3b82f655;border-color:var(--blue)}.toggle{display:flex;align-items:center;justify-content:space-between;color:var(--text)}.toggle input{width:20px;height:20px}.hint{font-size:.78rem;color:var(--muted);line-height:1.45}.danger-zone{border-color:#ef444466}.danger-zone h2{color:var(--red)}
    #toast{position:fixed;right:18px;bottom:18px;max-width:330px;padding:12px 15px;border-radius:9px;opacity:0;transform:translateY(12px);transition:.25s;pointer-events:none}.show{opacity:1!important;transform:translateY(0)!important}.toast-ok{color:#fff;background:#16a34a}.toast-err{color:#fff;background:#dc2626}.toast-info{color:#fff;background:#2563eb}.footer{text-align:center;color:var(--muted);font-size:.78rem;margin:22px 0 8px}.last{font-size:.8rem;color:var(--muted)}
  </style>
</head>
<body><main class="shell">
  <header class="header"><i>🔋</i><div><h1>ESP32-BM200 Gateway</h1><p>ANCEL BM200 / BM6 battery monitor</p></div></header>

  <section id="dashboardView" class="view">
    <div class="card"><div class="title">สถานะแบตเตอรี่</div><div id="emptyState" class="last">กำลังรอข้อมูลจาก BM200...</div><div id="metrics" class="grid hidden">
      <div class="metric"><div class="title">Voltage</div><div id="voltage" class="value blue">--</div></div>
      <div class="metric"><div class="title">SOC</div><div id="soc" class="value green">--</div></div>
      <div class="metric"><div class="title">Temperature</div><div id="temp" class="value orange">--</div></div>
      <div class="metric"><div class="title">Battery</div><div id="charge" class="value">--</div></div>
    </div></div>
    <div class="card"><div class="title">การเชื่อมต่อ</div><div id="status" class="status"><span class="badge warn">กำลังตรวจสอบ...</span></div><p id="ip" class="last"></p></div>
    <div class="card"><div class="actions"><a class="btn primary" href="/settings">⚙️ ตั้งค่า</a><button class="btn secondary" type="button" onclick="restartDevice()">↻ รีสตาร์ตอุปกรณ์</button></div></div>
  </section>

  <section id="settingsView" class="view hidden">
    <div class="card"><div class="actions"><a class="btn secondary" href="/">← กลับหน้าสถานะ</a></div></div>
    <form id="cfgForm" onsubmit="saveConfig(event)">
      <section class="card section"><h2>📶 Wi-Fi</h2><div class="section-body form-grid two">
        <label>ชื่อ Wi-Fi (SSID)<input id="wSSID" required maxlength="63" autocomplete="off"></label>
        <label>รหัสผ่าน Wi-Fi<input id="wPASS" type="password" maxlength="63" placeholder="เว้นว่างเพื่อใช้ค่าเดิม" autocomplete="new-password"></label>
      </div></section>
      <section class="card section"><h2>🦷 BM200 / BM6</h2><div class="section-body form-grid two">
        <label>BLE MAC Address<input id="bMAC" required maxlength="17" placeholder="AA:BB:CC:DD:EE:FF" style="text-transform:uppercase"></label>
        <label>ช่วงอ่านข้อมูล (วินาที)<input id="blInt" type="number" min="10" max="3600" value="60"></label>
      </div></section>
      <section class="card section"><h2>✈️ Telegram</h2><div class="section-body">
        <label class="toggle">เปิดแจ้งเตือน Telegram <input id="tgEn" type="checkbox"></label>
        <label>Bot Token<input id="tgTok" type="password" maxlength="127" placeholder="เว้นว่างเพื่อใช้ค่าเดิม" autocomplete="new-password"></label>
        <label>Chat ID<input id="tgCid" type="password" maxlength="31" placeholder="เว้นว่างเพื่อใช้ค่าเดิม" autocomplete="new-password"></label>
        <p id="tgHint" class="hint"></p><div class="actions"><button class="btn secondary" type="button" onclick="testTelegram()">📨 ทดสอบ Telegram</button></div>
      </div></section>
      <section class="card section"><h2>⚠️ เงื่อนไขแจ้งเตือน</h2><div class="section-body form-grid two">
        <label>แรงดันต่ำกว่า (V)<input id="vLow" type="number" min="10" max="14" step="0.1"></label>
        <label>SOC ต่ำกว่า (%)<input id="sLow" type="number" min="5" max="50"></label>
        <label>แจ้งเตือนซ้ำทุก (นาที)<input id="aCD" type="number" min="1" max="1440"></label>
      </div></section>
      <section class="card section"><h2>📡 MQTT (ตัวเลือก)</h2><div class="section-body form-grid two">
        <label class="toggle">เปิด MQTT <input id="mqttEn" type="checkbox"></label><span></span>
        <label>Broker<input id="mqttBrk" maxlength="63"></label><label>Port<input id="mqttPrt" type="number" min="1" max="65535"></label>
        <label>Topic<input id="mqttTop" maxlength="63"></label>
      </div></section>
      <div class="card"><div class="actions"><button class="btn primary" type="submit">💾 บันทึกและรีสตาร์ต</button><a class="btn secondary" href="/">ยกเลิก</a></div></div>
    </form>
    <section class="card section danger-zone"><h2>พื้นที่อันตราย</h2><div class="section-body"><p class="hint">Factory Reset จะลบการตั้งค่าจาก NVS ทั้งหมด อุปกรณ์จะกลับไปโหมดตั้งค่า Wi-Fi</p><div class="actions"><button class="btn danger" type="button" onclick="factoryReset()">🗑 ล้างการตั้งค่าทั้งหมด</button></div></div></section>
  </section>
  <p class="footer">ESP32-BM200 Gateway</p>
</main><div id="toast"></div>
<script>
const isSettings=location.pathname==='/settings';
const $=id=>document.getElementById(id);
function toast(message,type='info'){const el=$('toast');el.textContent=message;el.className='show toast-'+type;clearTimeout(el._t);el._t=setTimeout(()=>el.className='',3500)}
function setValue(id,value){const el=$(id);if(el)el.value=value??''}
function setChecked(id,value){const el=$(id);if(el)el.checked=!!value}
function value(id){const el=$(id);return el.type==='checkbox'?(el.checked?'1':'0'):el.value}
function badge(label,ok){return `<span class="badge ${ok?'ok':'bad'}">${ok?'●':'●'} ${label}</span>`}

async function refreshStatus(){try{const r=await fetch('/api/status');const d=await r.json();$('status').innerHTML=badge('Wi-Fi '+(d.wifi?'เชื่อมต่อ':'ขาดการเชื่อมต่อ'),d.wifi)+badge('BLE '+(d.ble?'เชื่อมต่อ':'กำลังรอ'),d.ble);$('ip').textContent=d.wifi&&d.ip?`IP: ${d.ip}`:'';if(d.valid){$('emptyState').classList.add('hidden');$('metrics').classList.remove('hidden');$('voltage').textContent=d.voltage.toFixed(2)+' V';$('soc').textContent=d.soc+'%';$('temp').textContent=d.temperature+'°C';$('charge').textContent=d.charging?'ชาร์จ':'ใช้งาน'}else{$('emptyState').classList.remove('hidden');$('metrics').classList.add('hidden')}}catch(e){$('status').innerHTML='<span class="badge bad">● ติดต่ออุปกรณ์ไม่ได้</span>'}}

async function loadConfig(){try{const r=await fetch('/api/config');const c=await r.json();setValue('wSSID',c.wSSID);setValue('bMAC',c.bMAC);setValue('blInt',c.blInt);setChecked('tgEn',c.tgEn);setValue('vLow',c.vLow);setValue('sLow',c.sLow);setValue('aCD',c.aCD);setChecked('mqttEn',c.mqttEn);setValue('mqttBrk',c.mqttBrk);setValue('mqttPrt',c.mqttPrt);setValue('mqttTop',c.mqttTop);$('tgHint').textContent=c.tgConfigured?'มี Telegram credentials อยู่แล้ว หากไม่ต้องการเปลี่ยน ให้เว้นสองช่องด้านบนว่างไว้':'ยังไม่มี Telegram credentials — กรอก Token และ Chat ID เพื่อเปิดใช้'}catch(e){toast('โหลดการตั้งค่าไม่สำเร็จ','err')}}

async function saveConfig(event){event.preventDefault();const mac=value('bMAC').trim().toUpperCase();if(!/^([0-9A-F]{2}:){5}[0-9A-F]{2}$/.test(mac)){toast('กรุณากรอก BLE MAC Address ให้ถูกต้อง','err');return}const body=new URLSearchParams({wSSID:value('wSSID').trim(),wPASS:value('wPASS'),bMAC:mac,blInt:value('blInt'),tgEn:value('tgEn'),tgTok:value('tgTok'),tgCid:value('tgCid'),vLow:value('vLow'),sLow:value('sLow'),aCD:value('aCD'),mqttEn:value('mqttEn'),mqttBrk:value('mqttBrk').trim(),mqttPrt:value('mqttPrt'),mqttTop:value('mqttTop').trim()});try{const r=await fetch('/save',{method:'POST',body});const j=await r.json();if(!r.ok||!j.ok){toast(j.error||'บันทึกไม่สำเร็จ','err');return}toast('บันทึกแล้ว กำลังรีสตาร์ต...','ok');setTimeout(()=>location.href='/',5000)}catch(e){toast('ไม่สามารถเชื่อมต่ออุปกรณ์ได้','err')}}

async function testTelegram(){toast('กำลังส่ง Telegram...','info');try{const body=new URLSearchParams({tgTok:value('tgTok'),tgCid:value('tgCid')});const r=await fetch('/test-tg',{method:'POST',body});const j=await r.json();toast(j.ok?'ส่ง Telegram สำเร็จ':'ส่งไม่สำเร็จ ตรวจ Token และ Chat ID',j.ok?'ok':'err')}catch(e){toast('ทดสอบ Telegram ไม่สำเร็จ','err')}}
async function restartDevice(){if(!confirm('รีสตาร์ตอุปกรณ์ตอนนี้?'))return;try{await fetch('/restart',{method:'POST'});toast('กำลังรีสตาร์ต...','info');setTimeout(()=>location.reload(),5000)}catch(e){toast('ไม่สามารถสั่งรีสตาร์ตได้','err')}}
async function factoryReset(){if(prompt('พิมพ์ RESET เพื่อยืนยันการล้างการตั้งค่าทั้งหมด')!=='RESET')return;try{await fetch('/factory',{method:'POST'});toast('ล้างค่าแล้ว กำลังรีสตาร์ต...','info');setTimeout(()=>location.href='/settings',5000)}catch(e){toast('ไม่สามารถล้างการตั้งค่าได้','err')}}

if(isSettings){$('dashboardView').classList.add('hidden');$('settingsView').classList.remove('hidden');loadConfig()}else{refreshStatus();setInterval(refreshStatus,5000)}
</script></body></html>
)rawhtml";

// Sending the complete portal in one write can fail after BLE has reserved
// most of the ESP32 heap. Stream it in small HTTP chunks instead.
inline void sendPortalPage(WebServer& srv) {
  constexpr size_t CHUNK_SIZE = 1024;
  const size_t pageLength = strlen_P(PORTAL_PAGE);

  srv.setContentLength(CONTENT_LENGTH_UNKNOWN);
  srv.send(200, "text/html", "");

  for (size_t offset = 0; offset < pageLength; offset += CHUNK_SIZE) {
    const size_t chunkLength = min(CHUNK_SIZE, pageLength - offset);
    srv.sendContent_P(PORTAL_PAGE + offset, chunkLength);
    delay(0);  // Let the Wi-Fi stack flush each chunk.
  }
  srv.sendContent("");  // Finish the chunked HTTP response.
}

inline void setupWebHandlers(
    WebServer& srv,
    AppConfig& cfg,
    Preferences& prefs,
    volatile BatteryData& batData,
    SemaphoreHandle_t mutex) {
  srv.on("/", HTTP_GET, [&srv, &cfg]() {
    if (!hasInitialConfig(cfg)) {
      srv.sendHeader("Location", "/settings", true);
      srv.send(302, "text/plain", "Open settings");
      return;
    }
    sendPortalPage(srv);
  });
  srv.on("/settings", HTTP_GET, [&srv]() {
    sendPortalPage(srv);
  });

  srv.on("/api/status", HTTP_GET, [&srv, &batData, mutex]() {
    BatteryData bd;
    if (xSemaphoreTake(mutex, pdMS_TO_TICKS(50)) == pdTRUE) {
      bd = BatteryData(batData);
      xSemaphoreGive(mutex);
    }
    JsonDocument doc;
    doc["valid"] = bd.valid;
    doc["voltage"] = bd.valid ? round(bd.voltage * 100) / 100.0 : 0;
    doc["temperature"] = bd.temperature;
    doc["soc"] = bd.soc;
    doc["charging"] = bd.isCharging;
    doc["wifi"] = WiFi.status() == WL_CONNECTED;
    doc["ble"] = isBleConnected();
    doc["ip"] = WiFi.localIP().toString();
    String out;
    serializeJson(doc, out);
    srv.send(200, "application/json", out);
  });

  // Retained for integrations that used the older endpoint.
  srv.on("/api/data", HTTP_GET, [&srv, &batData, mutex]() {
    BatteryData bd;
    if (xSemaphoreTake(mutex, pdMS_TO_TICKS(50)) == pdTRUE) {
      bd = BatteryData(batData);
      xSemaphoreGive(mutex);
    }
    JsonDocument doc;
    doc["valid"] = bd.valid;
    doc["voltage"] = bd.valid ? round(bd.voltage * 100) / 100.0 : 0;
    doc["temperature"] = bd.temperature;
    doc["soc"] = bd.soc;
    doc["charging"] = bd.isCharging;
    String out;
    serializeJson(doc, out);
    srv.send(200, "application/json", out);
  });

  srv.on("/api/config", HTTP_GET, [&srv, &cfg]() {
    JsonDocument doc;
    doc["wSSID"] = cfg.wifiSSID;
    doc["bMAC"] = cfg.bm6MAC;
    doc["blInt"] = cfg.bleReadIntervalSec;
    doc["tgEn"] = cfg.telegramEnabled;
    doc["tgConfigured"] = strlen(cfg.tgBotToken) > 0 && strlen(cfg.tgChatId) > 0;
    doc["vLow"] = cfg.voltLowThreshold;
    doc["sLow"] = cfg.socLowThreshold;
    doc["aCD"] = cfg.alertCooldownMin;
    doc["mqttEn"] = cfg.mqttEnabled;
    doc["mqttBrk"] = cfg.mqttBroker;
    doc["mqttPrt"] = cfg.mqttPort;
    doc["mqttTop"] = cfg.mqttTopic;
    String out;
    serializeJson(doc, out);
    srv.send(200, "application/json", out);
  });

  srv.on("/save", HTTP_POST, [&srv, &cfg, &prefs]() {
    String ssid = webArg(srv, "wSSID");
    String mac = webArg(srv, "bMAC");
    mac.toUpperCase();
    if (!ssid.length()) {
      srv.send(400, "application/json", "{\"ok\":false,\"error\":\"ต้องระบุชื่อ Wi-Fi\"}");
      return;
    }
    if (!isValidMacAddress(mac)) {
      srv.send(400, "application/json", "{\"ok\":false,\"error\":\"BLE MAC Address ไม่ถูกต้อง\"}");
      return;
    }
    strlcpy(cfg.wifiSSID, ssid.c_str(), sizeof(cfg.wifiSSID));
    String pass = webArg(srv, "wPASS");
    if (pass.length()) strlcpy(cfg.wifiPass, pass.c_str(), sizeof(cfg.wifiPass));
    strlcpy(cfg.bm6MAC, mac.c_str(), sizeof(cfg.bm6MAC));
    cfg.bleReadIntervalSec = constrain(webArg(srv, "blInt", "60").toInt(), 10, 3600);
    cfg.telegramEnabled = webArg(srv, "tgEn", "0") == "1";
    String token = webArg(srv, "tgTok");
    String chatId = webArg(srv, "tgCid");
    if (token.length()) strlcpy(cfg.tgBotToken, token.c_str(), sizeof(cfg.tgBotToken));
    if (chatId.length()) strlcpy(cfg.tgChatId, chatId.c_str(), sizeof(cfg.tgChatId));
    cfg.voltLowThreshold = constrain(webArg(srv, "vLow", "11.8").toFloat(), 10.0f, 14.0f);
    cfg.socLowThreshold = constrain(webArg(srv, "sLow", "20").toInt(), 5, 50);
    cfg.alertCooldownMin = constrain(webArg(srv, "aCD", "30").toInt(), 1, 1440);
    cfg.mqttEnabled = webArg(srv, "mqttEn", "0") == "1";
    strlcpy(cfg.mqttBroker, webArg(srv, "mqttBrk").c_str(), sizeof(cfg.mqttBroker));
    cfg.mqttPort = constrain(webArg(srv, "mqttPrt", "1883").toInt(), 1, 65535);
    strlcpy(cfg.mqttTopic, webArg(srv, "mqttTop").c_str(), sizeof(cfg.mqttTopic));
    saveConfig(prefs, cfg);
    srv.send(200, "application/json", "{\"ok\":true}");
    delay(750);
    ESP.restart();
  });

  srv.on("/test-tg", HTTP_POST, [&srv, &cfg]() {
    String token = webArg(srv, "tgTok");
    String chatId = webArg(srv, "tgCid");
    if (!token.length()) token = cfg.tgBotToken;
    if (!chatId.length()) chatId = cfg.tgChatId;
    bool ok = sendTelegramTest(token.c_str(), chatId.c_str());
    srv.send(200, "application/json", ok ? "{\"ok\":true}" : "{\"ok\":false}");
  });

  srv.on("/restart", HTTP_POST, [&srv]() {
    srv.send(200, "application/json", "{\"ok\":true}");
    delay(500);
    ESP.restart();
  });

  srv.on("/factory", HTTP_POST, [&srv, &prefs]() {
    prefs.begin("bm200cfg", false);
    prefs.clear();
    prefs.end();
    srv.send(200, "application/json", "{\"ok\":true}");
    delay(500);
    ESP.restart();
  });

  srv.onNotFound([&srv]() { srv.send(404, "text/plain", "Not Found"); });
}
