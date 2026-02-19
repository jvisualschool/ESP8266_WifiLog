#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ── OLED ─────────────────────────────────────────────────────────────────────
#define OLED_SDA     14        // D5 (GPIO 14)
#define OLED_SCL     12        // D6 (GPIO 12)
#define SCREEN_W     128
#define SCREEN_H     64

Adafruit_SSD1306 display(SCREEN_W, SCREEN_H, &Wire, -1);
static bool oledOK = false;

// ── WiFi ────────────────────────────────────────────────────────────────────
#include "config.h"   // WIFI_SSID / WIFI_PASS (gitignored)

// ── Web Server ───────────────────────────────────────────────────────────────
ESP8266WebServer server(80);

// ── Log Buffer ───────────────────────────────────────────────────────────────
#define MAX_LOG_LINES 100
#define MAX_MSG_LEN   120

struct LogEntry {
    unsigned long ts;
    char level[6];       // "INFO\0" | "WARN\0" | "ERROR" | "DEBUG"
    char msg[MAX_MSG_LEN];
};

static LogEntry logBuffer[MAX_LOG_LINES];
static int logHead  = 0;
static int logTail  = 0;
static int logCount = 0;

// ── OLED Update ──────────────────────────────────────────────────────────────
void updateOLED() {
    if (!oledOK) return;
    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);
    display.setTextWrap(false);

    if (logCount == 0) {
        display.setTextSize(1);
        display.setCursor(8, 28);
        display.print(F("Waiting for logs..."));
        display.display();
        return;
    }

    // 가장 최근 로그 항목
    int idx = (logTail - 1 + MAX_LOG_LINES) % MAX_LOG_LINES;
    LogEntry& e = logBuffer[idx];

    // ─ 상단: 시간 + 레벨 ─────────────────────
    char timeBuf[9];
    time_t t = (time_t)e.ts;
    struct tm* ti = localtime(&t);
    strftime(timeBuf, sizeof(timeBuf), "%H:%M:%S", ti);

    display.setTextSize(1);
    display.setCursor(0, 0);
    display.print(timeBuf);
    display.print(' ');
    display.print(e.level);

    // ─ 구분선 ────────────────────────────────
    display.drawFastHLine(0, 10, 128, SSD1306_WHITE);

    // ─ 메시지 (최대 3줄, 한 줄 21자) ─────────
    int msgLen = strlen(e.msg);
    for (int row = 0; row < 3 && row * 21 < msgLen; row++) {
        char line[22];
        int start = row * 21;
        int len = (msgLen - start < 21) ? msgLen - start : 21;
        memcpy(line, e.msg + start, len);
        line[len] = '\0';
        display.setCursor(0, 17 + row * 11);
        display.print(line);
    }

    // ─ 하단 상태 ────────────────────────────
    display.setCursor(0, 48);
    if (WiFi.status() == WL_CONNECTED) {
        display.print(WiFi.localIP().toString());
    } else {
        display.print(F("Connecting..."));
    }

    display.setCursor(0, 56);
    display.printf("#%d  Heap:%dK", logCount, ESP.getFreeHeap() / 1024);

    display.display();
}

void addLog(const char* level, const String& msg) {
    logBuffer[logTail].ts = (unsigned long)time(nullptr);
    strncpy(logBuffer[logTail].level, level, 5);
    logBuffer[logTail].level[5] = '\0';
    strncpy(logBuffer[logTail].msg, msg.c_str(), MAX_MSG_LEN - 1);
    logBuffer[logTail].msg[MAX_MSG_LEN - 1] = '\0';

    logTail = (logTail + 1) % MAX_LOG_LINES;
    if (logCount < MAX_LOG_LINES) {
        logCount++;
    } else {
        logHead = (logHead + 1) % MAX_LOG_LINES;  // 가장 오래된 항목 덮어쓰기
    }

    Serial.printf("[%7lums][%s] %s\n", millis(), level, msg.c_str());
    updateOLED();
}

#define LOG_INFO(m)  addLog("INFO",  (m))
#define LOG_WARN(m)  addLog("WARN",  (m))
#define LOG_ERROR(m) addLog("ERROR", (m))
#define LOG_DEBUG(m) addLog("DEBUG", (m))

// ── Web UI (PROGMEM) ─────────────────────────────────────────────────────────
const char HTML_INDEX[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="ko">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>ESP8266 WifiLog</title>
<script src="https://unpkg.com/lucide@latest/dist/umd/lucide.min.js"></script>
<style>
*{box-sizing:border-box;margin:0;padding:0}
body{background:#1e1e1e;color:#d4d4d4;font-family:'Courier New',monospace;height:100vh;display:flex;flex-direction:column;overflow:hidden}
header{background:#252526;padding:10px 14px;display:flex;align-items:center;gap:10px;border-bottom:1px solid #3c3c3c;flex-shrink:0}
#dot{width:9px;height:9px;border-radius:50%;background:#555;flex-shrink:0;transition:background .3s}
#dot.on{background:#4ec9b0}
h1{font-size:20px;color:#ccc;flex:1}
#clr{background:none;border:1px solid #555;color:#f48771;padding:6px 14px;border-radius:3px;cursor:pointer;font-size:15px;font-family:monospace;margin-left:4px}
#clr:hover{border-color:#f48771}
#logs{flex:1;overflow-y:auto;padding:8px 10px}
.l{padding:2px 6px;font-size:16px;line-height:1.7;white-space:pre-wrap;word-break:break-all;border-radius:2px}
.l:hover{background:#2a2d2e}
.ts{color:#4a4a4a;margin-right:8px;user-select:none}
.lv{font-weight:bold;margin-right:10px;display:inline-block;width:56px}
.E{color:#e74c3c}
.W{color:#f39c12}
.I{color:#4fc1ff}
.D{color:#666}
footer{background:#252526;padding:10px 16px;font-size:16px;color:#999;border-top:1px solid #3c3c3c;display:flex;gap:20px;flex-shrink:0}
#fs{margin-left:auto}
@keyframes blink{0%,100%{opacity:1}50%{opacity:0.2}}
#fs.live{color:#4ec9b0;animation:blink 1.4s ease-in-out infinite}
#mode-wrap{display:flex;align-items:center;gap:6px;border-right:1px solid #3c3c3c;padding-right:14px}
#demo-cb{accent-color:#4ec9b0;width:15px;height:15px;cursor:pointer;flex-shrink:0}
.m-on{color:#4ec9b0;font-size:15px;font-family:monospace}.m-off{color:#555;font-size:15px;font-family:monospace}.m-sep{color:#444}
svg.lucide{width:1.1em;height:1.1em;vertical-align:-0.15em;flex-shrink:0}
#retro-wrap{display:flex;align-items:center;gap:6px;border-left:1px solid #3c3c3c;padding-left:14px;cursor:pointer;font-size:15px;font-family:monospace;color:#888;user-select:none}
#retro-cb{accent-color:#00ff41;width:15px;height:15px;cursor:pointer;flex-shrink:0}
@keyframes flicker{0%,89%,100%{opacity:1}90%{opacity:.97}92%{opacity:.94}94%{opacity:.98}96%{opacity:.95}98%{opacity:.99}}
@keyframes scanroll{from{background-position:0 0}to{background-position:0 8px}}
body.retro{background:#030a03;animation:flicker 7s ease-in-out infinite}
body.retro::before{content:'';position:fixed;inset:0;background:repeating-linear-gradient(0deg,rgba(0,0,0,.22) 0px,rgba(0,0,0,.22) 1px,transparent 1px,transparent 4px);pointer-events:none;z-index:9998;animation:scanroll 0.15s linear infinite}
body.retro::after{content:'';position:fixed;inset:0;background:radial-gradient(ellipse at center,transparent 50%,rgba(0,8,0,.9) 100%);pointer-events:none;z-index:9999}
body.retro header{background:#030a03;border-bottom-color:#003300}
body.retro footer{background:#030a03;border-top-color:#003300;color:#006600}
body.retro #logs{background:#030a03}
body.retro h1{color:#00ff41;text-shadow:0 0 14px #00ff41,0 0 4px #00cc33}
body.retro #dot.on{background:#00ff41;box-shadow:0 0 8px #00ff41}
body.retro .ts{color:#004d00}
body.retro .I{color:#00ff41;text-shadow:0 0 7px rgba(0,255,65,.8)}
body.retro .W{color:#aaff00;text-shadow:0 0 7px rgba(170,255,0,.8)}
body.retro .E{color:#ff4400;text-shadow:0 0 8px rgba(255,68,0,.9)}
body.retro .D{color:#007700}
body.retro #clr{border-color:#004400;color:#00aa33}
body.retro #clr:hover{border-color:#00ff41;color:#00ff41}
body.retro #fs.live{color:#00ff41;text-shadow:0 0 8px #00ff41}
body.retro #mode-wrap{border-right-color:#003300}
body.retro .m-on{color:#00ff41}
body.retro .m-off{color:#004400}
body.retro .m-sep{color:#002200}
body.retro #retro-wrap{color:#00aa33;border-left-color:#003300}
body.retro svg.lucide{color:#00ff41}
</style>
</head>
<body>
<header>
  <div id="dot"></div>
  <h1><i data-lucide="radio"></i> ESP8266 WifiLog</h1>
  <span id="mode-wrap">
    <input type="checkbox" id="demo-cb" checked>
    <span id="dl" class="m-on">Demo</span>
    <span class="m-sep">|</span>
    <span id="rl" class="m-off">Real</span>
  </span>
  <button id="clr"><i data-lucide="trash-2"></i> Clear</button>
  <label id="retro-wrap"><input type="checkbox" id="retro-cb"> Retro</label>
</header>
<div id="logs"></div>
<footer>
  <span id="fu">Uptime: --</span>
  <span id="fh">Heap: --</span>
  <span id="fc">Lines: 0</span>
  <span id="fs">connecting...</span>
</footer>
<script>
var lastTs=0, all=[];
var logsEl=document.getElementById('logs');

document.getElementById('clr').addEventListener('click',function(){
  fetch('/logs/clear',{method:'POST'}).then(function(){
    all=[];lastTs=0;render();
  });
});

function fmt(ts){
  var d=new Date(ts*1000);
  return [d.getHours(),d.getMinutes(),d.getSeconds()]
    .map(function(x){return x<10?'0'+x:x}).join(':');
}
function fmtMs(ms){
  var s=Math.floor(ms/1000);
  return [Math.floor(s/3600),Math.floor((s%3600)/60),s%60]
    .map(function(x){return x<10?'0'+x:x}).join(':');
}

function esc(s){
  return s.replace(/&/g,'&amp;').replace(/</g,'&lt;').replace(/>/g,'&gt;');
}

function render(){
  var atBottom = logsEl.scrollHeight - logsEl.scrollTop - logsEl.clientHeight < 60;
  var html='';
  all.forEach(function(l){
    var c=l.level[0];
    html+='<div class="l"><span class="ts">'+fmt(l.ts)+'</span>'
         +'<span class="lv '+c+'">'+l.level+'</span>'
         +'<span class="'+c+'">'+esc(l.msg)+'</span></div>';
  });
  logsEl.innerHTML=html;
  if(atBottom) logsEl.scrollTop=logsEl.scrollHeight;
  document.getElementById('fc').textContent='Lines: '+all.length;
}

function poll(){
  fetch('/logs?since='+lastTs)
    .then(function(r){return r.json();})
    .then(function(d){
      document.getElementById('dot').className='on';
      var fs=document.getElementById('fs');fs.textContent='● live';fs.className='live';
      if(d.logs && d.logs.length>0){
        d.logs.forEach(function(l){if(l.ts>lastTs)lastTs=l.ts;});
        all=all.concat(d.logs);
        if(all.length>2000) all=all.slice(-2000);
        render();
      }
      if(d.uptime!==undefined){
        document.getElementById('fu').textContent='Uptime: '+fmtMs(d.uptime);
        document.getElementById('fh').textContent='Heap: '+Math.round(d.free_heap/1024)+'KB';
      }
    })
    .catch(function(){
      document.getElementById('dot').className='';
      var fs=document.getElementById('fs');fs.textContent='○ reconnecting...';fs.className='';
    });
}

document.getElementById('demo-cb').addEventListener('change',function(){
  var on=this.checked;
  document.getElementById('dl').className=on?'m-on':'m-off';
  document.getElementById('rl').className=on?'m-off':'m-on';
  fetch('/demo?on='+(on?'1':'0'),{method:'POST'});
});

document.getElementById('retro-cb').addEventListener('change',function(){
  document.body.classList.toggle('retro',this.checked);
});

poll();
setInterval(poll,2000);
lucide.createIcons();
</script>
</body>
</html>
)rawliteral";

// ── JSON helper ───────────────────────────────────────────────────────────────
String jsonEscape(const char* s) {
    String out;
    out.reserve(strlen(s) + 8);
    while (*s) {
        switch (*s) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            default:   out += *s;
        }
        s++;
    }
    return out;
}

// ── HTTP Handlers ─────────────────────────────────────────────────────────────
void handleRoot() {
    server.sendHeader("Cache-Control", "no-cache");
    server.send_P(200, "text/html", HTML_INDEX);
}

void handleLogs() {
    unsigned long since = 0;
    if (server.hasArg("since")) {
        since = strtoul(server.arg("since").c_str(), nullptr, 10);
    }

    String json;
    json.reserve(512);
    json = F("{\"logs\":[");
    bool first = true;

    for (int i = 0; i < logCount; i++) {
        int idx = (logHead + i) % MAX_LOG_LINES;
        if (logBuffer[idx].ts > since) {
            if (!first) json += ',';
            json += F("{\"ts\":");
            json += logBuffer[idx].ts;
            json += F(",\"level\":\"");
            json += logBuffer[idx].level;
            json += F("\",\"msg\":\"");
            json += jsonEscape(logBuffer[idx].msg);
            json += F("\"}");
            first = false;
        }
    }

    json += F("],\"uptime\":");
    json += millis();
    json += F(",\"free_heap\":");
    json += ESP.getFreeHeap();
    json += '}';

    server.sendHeader("Access-Control-Allow-Origin", "*");
    server.send(200, F("application/json"), json);
}

void handleClear() {
    logHead = logTail = logCount = 0;
    LOG_INFO("Log buffer cleared by user");
    server.send(200, F("application/json"), F("{\"ok\":true}"));
}

void handleStatus() {
    String json;
    json = F("{\"uptime\":");
    json += millis();
    json += F(",\"free_heap\":");
    json += ESP.getFreeHeap();
    json += F(",\"rssi\":");
    json += WiFi.RSSI();
    json += F(",\"ip\":\"");
    json += WiFi.localIP().toString();
    json += F("\",\"log_count\":");
    json += logCount;
    json += '}';
    server.send(200, F("application/json"), json);
}

void handleNotFound() {
    server.send(404, F("text/plain"), F("Not found"));
}

// ── Demo Mode ─────────────────────────────────────────────────────────────────
static bool demoMode = true;

void handleDemo() {
    if (server.hasArg("on")) {
        demoMode = server.arg("on") == "1";
        LOG_INFO(String("Demo mode: ") + (demoMode ? "ON" : "OFF"));
    }
    server.send(200, F("application/json"),
                demoMode ? F("{\"demo\":true}") : F("{\"demo\":false}"));
}

// ── Demo Log Generator ────────────────────────────────────────────────────────
static unsigned long lastDemo = 0;
static int demoIdx = 0;

void demoLogs() {
    if (!demoMode) return;
    if (millis() - lastDemo < 3000) return;
    lastDemo = millis();
    demoIdx++;

    switch (demoIdx % 12) {
        case  0: LOG_INFO ("Heartbeat | uptime=" + String(millis()/1000) + "s"); break;
        case  1: LOG_DEBUG("Free heap: " + String(ESP.getFreeHeap()) + " bytes"); break;
        case  2: LOG_INFO ("WiFi RSSI: " + String(WiFi.RSSI()) + " dBm"); break;
        case  3: LOG_INFO ("Temp sensor: " + String(20 + random(0,15)) + "." + String(random(0,9)) + " C"); break;
        case  4: LOG_WARN ("Humidity above threshold: " + String(75 + random(0,20)) + "%"); break;
        case  5: LOG_DEBUG("HTTP clients active, heap=" + String(ESP.getFreeHeap())); break;
        case  6: LOG_INFO ("TX packet: " + String(64 + random(0,512)) + " bytes"); break;
        case  7: LOG_ERROR("I2C timeout on device 0x" + String(0x48 + random(0,4), HEX)); break;
        case  8: LOG_INFO ("Sensor poll OK"); break;
        case  9: LOG_WARN ("Battery low: 3." + String(random(0,3)) + "V"); break;
        case 10: LOG_DEBUG("Loop cycle #" + String(demoIdx)); break;
        case 11: LOG_INFO ("Client connected: 192.168.0." + String(10 + random(0,50))); break;
    }
}

// ── Setup ─────────────────────────────────────────────────────────────────────
void setup() {
    Serial.begin(115200);
    delay(200);
    Serial.println();
    Serial.println(F("==========================="));
    Serial.println(F("  WifiLog v1.0 starting..."));
    Serial.println(F("==========================="));

    // OLED 초기화
    Wire.begin(OLED_SDA, OLED_SCL);
    if (display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
        oledOK = true;
        display.clearDisplay();
        display.setTextColor(SSD1306_WHITE);
        display.setTextSize(1);
        display.setCursor(16, 20);
        display.print(F("ESP8266 WifiLog"));
        display.setCursor(28, 34);
        display.print(F("Starting..."));
        display.display();
        Serial.println(F("OLED OK"));
    } else {
        Serial.println(F("OLED not found, skipping"));
    }

    LOG_INFO("WifiLog v1.0 booting");
    LOG_INFO("Connecting to WiFi: " + String(WIFI_SSID));

    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASS);

    int retries = 0;
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print('.');
        if (++retries > 40) {
            LOG_ERROR("WiFi failed! Restarting in 3s...");
            delay(3000);
            ESP.restart();
        }
    }

    Serial.println();
    String ip = WiFi.localIP().toString();
    LOG_INFO("WiFi connected! IP: " + ip);
    LOG_INFO("RSSI: " + String(WiFi.RSSI()) + " dBm");
    LOG_INFO("Free heap: " + String(ESP.getFreeHeap()) + " bytes");

    // NTP 시간 동기화 (KST = UTC+9)
    configTime(9 * 3600, 0, "pool.ntp.org", "time.nist.gov");
    LOG_INFO("Syncing NTP time...");
    Serial.print("NTP");
    int ntpWait = 0;
    while (time(nullptr) < 1000000000UL && ntpWait < 20) {
        delay(500);
        Serial.print(".");
        ntpWait++;
    }
    Serial.println();
    if (time(nullptr) > 1000000000UL) {
        time_t now = time(nullptr);
        struct tm* t = localtime(&now);
        char buf[32];
        strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S (KST)", t);
        LOG_INFO("Time synced: " + String(buf));
    } else {
        LOG_WARN("NTP sync failed, timestamps may be incorrect");
    }

    server.on("/",           HTTP_GET,  handleRoot);
    server.on("/logs",       HTTP_GET,  handleLogs);
    server.on("/logs/clear", HTTP_POST, handleClear);
    server.on("/status",     HTTP_GET,  handleStatus);
    server.on("/demo",       HTTP_POST, handleDemo);
    server.onNotFound(handleNotFound);
    server.begin();

    LOG_INFO("Web server started on port 80");

    Serial.println();
    Serial.println(F("╔══════════════════════════════╗"));
    Serial.printf( "║  http://%-20s  ║\n", (ip + "/").c_str());
    Serial.println(F("╚══════════════════════════════╝"));
    Serial.println();
}

// ── Loop ──────────────────────────────────────────────────────────────────────
void loop() {
    server.handleClient();
    demoLogs();
    yield();
}
