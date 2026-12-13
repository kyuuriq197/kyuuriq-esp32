#include "leds.h"
#include "mqtt.h"
#include "../config.h"

#include <Preferences.h>
#include <WiFi.h>
#include <stdio.h>

static const uint8_t LED_PINS[KQ_LED_COUNT] = {
    KQ_LED_PIN_1,
    KQ_LED_PIN_2,
    KQ_LED_PIN_3,
    KQ_LED_PIN_4,
};

static bool ledState[KQ_LED_COUNT] = {false, false, false, false};

static WebServer* web = nullptr;

// ------------------------------------------------------------
// NVS
// ------------------------------------------------------------

static void keyFor(uint8_t index, char* out, size_t size) {
  snprintf(out, size, "l%u", (unsigned)(index + 1));
}

static void saveLed(uint8_t index) {
  char key[4];
  keyFor(index, key, sizeof(key));

  Preferences p;
  p.begin("kqleds", false);
  p.putBool(key, ledState[index]);
  p.end();
}

// ------------------------------------------------------------
// GPIO
// ------------------------------------------------------------

static void applyLed(uint8_t index) {
  digitalWrite(LED_PINS[index], ledState[index] ? HIGH : LOW);
}

void ledsBegin() {
  Preferences p;
  p.begin("kqleds", true);

  for (uint8_t i = 0; i < KQ_LED_COUNT; i++) {
    pinMode(LED_PINS[i], OUTPUT);

    char key[4];
    keyFor(i, key, sizeof(key));
    ledState[i] = p.getBool(key, false);

    applyLed(i);
  }

  p.end();
}

void ledsSet(uint8_t index, bool on, bool persist) {
  if (index >= KQ_LED_COUNT) {
    return;
  }

  if (ledState[index] == on) {
    return;
  }

  ledState[index] = on;
  applyLed(index);

  if (persist) {
    saveLed(index);
  }

  mqttPublishState();
}

void ledsSetAll(bool on, bool persist) {
  bool changed = false;

  for (uint8_t i = 0; i < KQ_LED_COUNT; i++) {
    if (ledState[i] == on) {
      continue;
    }

    ledState[i] = on;
    applyLed(i);
    changed = true;

    if (persist) {
      saveLed(i);
    }
  }

  if (changed) {
    mqttPublishState();
  }
}

void ledsToggle(uint8_t index) {
  if (index >= KQ_LED_COUNT) {
    return;
  }

  ledsSet(index, !ledState[index]);
}

bool ledsGet(uint8_t index) {
  if (index >= KQ_LED_COUNT) {
    return false;
  }

  return ledState[index];
}

String ledsStateJson() {
  String s = "{\"leds\":[";

  for (uint8_t i = 0; i < KQ_LED_COUNT; i++) {
    if (i) {
      s += ',';
    }
    s += ledState[i] ? "true" : "false";
  }

  s += "],\"rssi\":";
  s += String(WiFi.RSSI());
  s += ",\"uptime\":";
  s += String(millis() / 1000);
  s += ",\"fw\":\"";
  s += KQ_VERSION;
  s += "\"}";

  return s;
}

// ------------------------------------------------------------
// Local web UI
// ------------------------------------------------------------

static void handlePage() {
  String page = R"rawliteral(<!DOCTYPE html>
<html lang="ru">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>KQ ESP · LEDs</title>
<style>
*{box-sizing:border-box;margin:0;padding:0}
body{font-family:Inter,-apple-system,"Segoe UI",Arial,sans-serif;background:radial-gradient(circle at top,#172033 0%,#0b0f17 45%,#06080d 100%);color:#f5f7fa;min-height:100vh;padding:28px 16px}
.wrap{max-width:760px;margin:auto}
.top{display:flex;justify-content:space-between;align-items:flex-start;gap:16px;margin-bottom:24px}
h1{font-size:30px;letter-spacing:-1px}h1 span{color:#65d6a6}
.sub{color:#8b98ac;margin-top:6px;font-size:14px}
.back{color:#65d6a6;text-decoration:none;font-size:14px;white-space:nowrap;margin-top:6px}
.grid{display:grid;grid-template-columns:repeat(2,1fr);gap:14px}
@media(max-width:520px){.grid{grid-template-columns:1fr}}
.led{position:relative;display:flex;flex-direction:column;align-items:flex-start;gap:4px;padding:20px;border-radius:16px;border:1px solid #263044;background:#111722;color:#f5f7fa;cursor:pointer;text-align:left;transition:.18s;font:inherit}
.led:hover{border-color:#3a4a63;transform:translateY(-1px)}
.led.on{border-color:#65d6a6;background:linear-gradient(160deg,rgba(101,214,166,.16),#111722 65%);box-shadow:0 0 30px rgba(101,214,166,.12)}
.dot{width:14px;height:14px;border-radius:50%;background:#2a3446;margin-bottom:12px;transition:.18s}
.led.on .dot{background:#65d6a6;box-shadow:0 0 16px #65d6a6}
.name{font-size:18px;font-weight:700}
.pin{color:#8b98ac;font-size:13px}
.state{position:absolute;right:18px;top:18px;font-size:12px;font-weight:700;color:#8b98ac;letter-spacing:1px}
.led.on .state{color:#65d6a6}
.actions{display:flex;gap:10px;margin-top:16px;flex-wrap:wrap}
.action{flex:1;min-width:150px;padding:14px;border-radius:11px;border:1px solid #2b3850;background:#161e2c;color:#f5f7fa;font:inherit;font-weight:600;cursor:pointer;transition:.18s}
.action:hover{border-color:#65d6a6}
.action.primary{background:#65d6a6;color:#052015;border-color:#65d6a6}
.hint{margin-top:18px;color:#8b98ac;font-size:13px;line-height:1.5}
.hint b{color:#f5f7fa}
</style>
</head>
<body>
<div class="wrap">
<div class="top">
<div>
<h1>KQ <span>LEDs</span></h1>
<div class="sub">4 канала · GPIO 4, 13, 18, 19</div>
</div>
<a class="back" href="/">← Назад</a>
</div>
<div class="grid">
)rawliteral";

  for (uint8_t i = 0; i < KQ_LED_COUNT; i++) {
    page += "<button class=\"led\" id=\"led";
    page += String(i);
    page += "\" onclick=\"toggle(";
    page += String(i);
    page += ")\"><span class=\"dot\"></span><span class=\"name\">LED ";
    page += String(i + 1);
    page += "</span><span class=\"pin\">GPIO ";
    page += String(LED_PINS[i]);
    page += "</span><span class=\"state\">OFF</span></button>";
  }

  page += R"rawliteral(</div>
<div class="actions">
<button class="action primary" onclick="all(1)">Все включить</button>
<button class="action" onclick="all(0)">Все выключить</button>
</div>
<p class="hint" id="hint">Состояние: <b>загрузка…</b></p>
</div>
<script>
const state=[false,false,false,false];
const hint=document.getElementById('hint');
function render(){
  for(let i=0;i<4;i++){
    const el=document.getElementById('led'+i);
    el.classList.toggle('on',state[i]);
    el.querySelector('.state').textContent=state[i]?'ON':'OFF';
  }
}
async function load(){
  try{
    const r=await fetch('/api/leds',{cache:'no-store'});
    const j=await r.json();
    for(let i=0;i<4;i++)state[i]=!!j.leds[i];
    render();
    hint.innerHTML='Связь: <b>локальная</b> · RSSI '+j.rssi+' dBm';
  }catch(e){
    hint.innerHTML='Связь: <b>нет</b>';
  }
}
async function toggle(i){
  const r=await fetch('/api/led?n='+(i+1)+'&on='+(state[i]?0:1));
  const j=await r.json();
  for(let k=0;k<4;k++)state[k]=!!j.leds[k];
  render();
}
async function all(on){
  const r=await fetch('/api/all?on='+(on?1:0));
  const j=await r.json();
  for(let k=0;k<4;k++)state[k]=!!j.leds[k];
  render();
}
render();load();setInterval(load,5000);
</script>
</body>
</html>)rawliteral";

  web->send(200, "text/html", page);
}

static void handleApiLeds() {
  web->sendHeader("Cache-Control", "no-store");
  web->send(200, "application/json", ledsStateJson());
}

static void handleApiLed() {
  if (!web->hasArg("n") || !web->hasArg("on")) {
    web->send(400, "application/json", "{\"error\":\"n and on required\"}");
    return;
  }

  int n = web->arg("n").toInt();
  if (n < 1 || n > KQ_LED_COUNT) {
    web->send(400, "application/json", "{\"error\":\"n must be 1..4\"}");
    return;
  }

  String value = web->arg("on");
  bool on = value == "1" || value == "true" || value == "on";

  ledsSet((uint8_t)(n - 1), on);
  web->send(200, "application/json", ledsStateJson());
}

static void handleApiAll() {
  String value = web->arg("on");
  bool on = value == "1" || value == "true" || value == "on";

  ledsSetAll(on);
  web->send(200, "application/json", ledsStateJson());
}

void ledsWebBegin(WebServer& server) {
  web = &server;
  server.on("/leds", HTTP_GET, handlePage);
  server.on("/api/leds", HTTP_GET, handleApiLeds);
  server.on("/api/led", HTTP_GET, handleApiLed);
  server.on("/api/all", HTTP_GET, handleApiAll);
}
