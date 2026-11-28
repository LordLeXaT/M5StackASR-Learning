/*
 * M5Stack learning firmware for the M5Stack Module ASR (CI1302, M147).
 *
 * - WiFi access point ONLY (no station mode, no stored credentials).
 *   The AP name, password and IP are shown on the LCD right after boot.
 * - Web UI to learn one wake word and eight command slots.
 * - VMUP v2 frame protocol over the module UART (pins: board_config.h).
 * - The module firmware is language neutral: recognition results carry
 *   ids 0 = wake word, 1..8 = user slot 1..8. The host labels them
 *   "wakeword" and "slot1".."slot8".
 * - Recognised ids call the user hooks in actions.cpp from the main loop.
 *
 * Frame format (both directions) — byte-exact, do not change:
 *   A5 FC <len16LE> <typ> <cmd> <seq> <data..len> <sum16LE> FB
 *   sum = typ + cmd + seq + data (uint16)
 */
#include <M5Unified.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include "board_config.h"
#include "actions.h"

// ==================== WiFi ACCESS POINT CONFIG — EDIT HERE ==================
static const char *AP_SSID = "ASR-Learn";        // network name to join
static const char *AP_PASS = "learntospeak";     // WPA2 password (>= 8 chars)
// The AP IP is the Arduino default, 192.168.4.1. Access point mode only:
// this firmware never connects to an existing network and stores nothing.
// =============================================================================

// ---------------------------------------------------------------- Protocol
static const uint8_t VMUP_HEAD0 = 0xA5;
static const uint8_t VMUP_HEAD1 = 0xFC;
static const uint8_t VMUP_TAIL  = 0xFB;

static const uint8_t T_CMD_DOWN = 0xA1;   // host -> module
static const uint8_t T_CMD_UP   = 0xA0;   // module -> host
static const uint8_t T_ACK      = 0xA2;
static const uint8_t T_NOTIFY   = 0xA3;

static const uint8_t C_ASR_RESULT   = 0x91;
static const uint8_t C_NOTIFY_STAT  = 0x9A;

// Learning commands (module firmware)
static const uint8_t CMD_LEARN_WAKE = 0xB0;
static const uint8_t CMD_LEARN_CMD  = 0xB1;
static const uint8_t CMD_DELETE_ALL = 0xB2;
static const uint8_t CMD_GET_STATUS = 0xB3;
static const uint8_t CMD_EXIT_LEARN = 0xB4;

// Standard notify events
static const uint8_t EV_POWERON      = 0xB0;
static const uint8_t EV_WAKEUP_ENTER = 0xB1;
static const uint8_t EV_WAKEUP_EXIT  = 0xB2;
// Learning events
static const uint8_t EV_LEARN_READY     = 0xC0;
static const uint8_t EV_LEARN_RECORDING = 0xC1;
static const uint8_t EV_LEARN_RETRY     = 0xC2;
static const uint8_t EV_LEARN_SUCCESS   = 0xC3;
static const uint8_t EV_LEARN_FAILED    = 0xC4;
static const uint8_t EV_LEARN_TOO_SHORT = 0xC5;
static const uint8_t EV_LEARN_CONFLICT  = 0xC6;
static const uint8_t EV_LEARN_EXITED    = 0xC7;
static const uint8_t EV_DELETE_DONE     = 0xC8;
static const uint8_t EV_SLOT_FULL       = 0xC9;

// Language-neutral recognition ids: 0 = wake word, 1..8 = slot 1..8.
static const char *ID_LABEL[9] =
    { "wakeword", "slot1", "slot2", "slot3", "slot4",
      "slot5", "slot6", "slot7", "slot8" };

// User hooks from actions.cpp, indexed by recognition id.
typedef void (*action_fn)(void);
static const action_fn ID_ACTION[9] =
    { wakeword, slot1, slot2, slot3, slot4, slot5, slot6, slot7, slot8 };

// ---------------------------------------------------------------- Globals
static WebServer server(80);
static DNSServer dns;

static uint8_t  seqCounter = 0;
static uint32_t validFrames = 0;
static uint8_t  lastNotifyCode = 0;
static uint32_t lastNotifyMs = 0;
static uint32_t evtSeq = 1;

struct Event {
    uint32_t id;
    uint32_t t;          // millis
    char     text[64];
};
static Event   events[24];
static uint8_t evtHead = 0;    // next write slot
static uint8_t evtCount = 0;

enum DevMode { MODE_IDLE, MODE_LISTENING, MODE_LEARNING };

struct State {
    bool     moduleAlive = false;
    int      wakeLearned = -1;
    int      cmdLearned  = -1;
    int      freeSlots   = -1;
    DevMode  mode        = MODE_IDLE;
    String   banner      = "Starting...";
    uint32_t bannerUntil = 0;          // 0 = show until replaced
    String   lastId      = "-";        // last recognised id label
} st;

// Pending user actions, dispatched from loop() (never from a web handler
// or the UART parser directly).
static uint8_t   actionQueue[16];
static uint16_t  aqIn = 0, aqOut = 0;

static void queueAction(uint8_t id)
{
    if (aqIn - aqOut < 16) actionQueue[aqIn++ % 16] = id;
}

// ---------------------------------------------------------------- Events
static void addEvent(const char *text)
{
    Event &e = events[evtHead];
    e.id = evtSeq++;
    e.t = millis();
    strncpy(e.text, text, sizeof(e.text) - 1);
    e.text[sizeof(e.text) - 1] = 0;
    evtHead = (evtHead + 1) % 24;
    if (evtCount < 24) evtCount++;
    Serial.printf("[EVT] %s\n", text);
}

// Redraw the whole LCD: banner, mode, last id, AP name / password / IP.
static void drawScreen()
{
    int w = M5.Display.width();
    int h = M5.Display.height();
    M5.Display.fillScreen(TFT_BLACK);
    M5.Display.setTextDatum(middle_center);

    bool listening = (st.mode == MODE_LISTENING);
    M5.Display.setTextColor(listening ? TFT_YELLOW : TFT_WHITE);
    M5.Display.setTextSize(listening ? 4 : 2);
    M5.Display.drawString(st.banner.c_str(), w / 2, h / 5);

    const char *modeTxt = (st.mode == MODE_IDLE)      ? "Status: idle"
                        : (st.mode == MODE_LISTENING) ? "Status: listening"
                                                      : "Status: learning";
    M5.Display.setTextSize(1);
    M5.Display.setTextColor(TFT_CYAN);
    M5.Display.drawString(modeTxt, w / 2, h / 2);
    M5.Display.setTextColor(TFT_SILVER);
    M5.Display.drawString(("Last recognised: " + st.lastId).c_str(), w / 2, h / 2 + 14);
    M5.Display.setTextColor(TFT_SILVER);
    M5.Display.drawString((String("AP: ") + AP_SSID).c_str(), w / 2, h - 46);
    M5.Display.drawString((String("Password: ") + AP_PASS).c_str(), w / 2, h - 32);
    M5.Display.setTextColor(TFT_GREEN);
    M5.Display.drawString((String("IP: ") + WiFi.softAPIP().toString()).c_str(), w / 2, h - 18);
}

static void setBanner(const char *txt, uint32_t holdMs, DevMode mode)
{
    st.banner = txt;
    st.bannerUntil = holdMs ? (millis() + holdMs) : 0;
    st.mode = mode;
    drawScreen();   // show immediately
}

// ---------------------------------------------------------------- VMUP send
static void vmupSend(uint8_t type, uint8_t cmd, const uint8_t *data, uint8_t len)
{
    uint8_t buf[64];
    uint16_t sum = type + cmd + (uint8_t)(seqCounter + 1);
    buf[0] = VMUP_HEAD0; buf[1] = VMUP_HEAD1;
    buf[2] = len & 0xFF; buf[3] = (len >> 8) & 0xFF;
    buf[4] = type; buf[5] = cmd; buf[6] = ++seqCounter;
    for (uint8_t i = 0; i < len; i++) { buf[7 + i] = data[i]; sum += data[i]; }
    buf[7 + len] = sum & 0xFF; buf[8 + len] = (sum >> 8) & 0xFF;
    buf[9 + len] = VMUP_TAIL;
    Serial.printf("[TX] typ=%02X cmd=%02X len=%d\n", type, cmd, len);
    ASR_SERIAL.write(buf, 10 + len);
}

static void vmupSimple(uint8_t cmd, uint8_t d0)
{
    uint8_t d[1] = {d0};
    vmupSend(T_CMD_DOWN, cmd, d, 1);
}

// ---------------------------------------------------------------- VMUP receive
enum RxState { RS_H0, RS_H1, RS_L0, RS_L1, RS_TYPE, RS_CMD, RS_SEQ, RS_DATA, RS_CK0, RS_CK1, RS_TAIL };
static RxState  rs = RS_H0;
static uint16_t rxLen = 0, rxCk = 0, rxDataPos = 0;
static uint8_t  rxType = 0, rxCmd = 0, rxDat[32];

static const char *evText(uint8_t ev)
{
    switch (ev)
    {
    case EV_POWERON:      setBanner("Module starting", 2500, MODE_IDLE);      return "Module starting (PowerOn)";
    case EV_WAKEUP_ENTER: setBanner("Listening...", 2000, MODE_LISTENING);    return "Wake word heard";
    case EV_WAKEUP_EXIT:  setBanner("Ready", 0, MODE_IDLE);                    return "Standby";
    case EV_LEARN_READY:     setBanner("Prompt playing...", 0, MODE_LEARNING); return "Prompt playing...";
    case EV_LEARN_RECORDING: setBanner("SPEAK NOW", 0, MODE_LISTENING);        return "Recording open - speak now";
    case EV_LEARN_RETRY:     setBanner("Try again", 6000, MODE_LEARNING);      M5.Speaker.tone(880, 120); return "Attempt invalid, please try again";
    case EV_LEARN_SUCCESS:   setBanner("SUCCESS", 6000, MODE_LEARNING);        M5.Speaker.tone(1320, 200); return "Learned successfully";
    case EV_LEARN_FAILED:    setBanner("FAILED", 6000, MODE_LEARNING);         M5.Speaker.tone(220, 300); return "Learning failed";
    case EV_LEARN_TOO_SHORT: setBanner("Too short - again", 6000, MODE_LEARNING); M5.Speaker.tone(880, 120); return "Sample too short";
    case EV_LEARN_CONFLICT:  setBanner("Word in use", 6000, MODE_LEARNING);    M5.Speaker.tone(220, 300); return "Conflict with built-in command";
    case EV_LEARN_EXITED:    setBanner("Learning ended", 4000, MODE_IDLE);     return "Learning mode exited";
    case EV_DELETE_DONE:     setBanner("All deleted", 4000, MODE_IDLE);        return "All entries deleted";
    case EV_SLOT_FULL:       setBanner("No free slot", 6000, MODE_LEARNING);   M5.Speaker.tone(220, 300); return "No free learning slot";
    default: return NULL;
    }
}

static void handleFrame(uint8_t type, uint8_t cmd, uint8_t *d, uint16_t len)
{
    validFrames++;
    if (type == T_NOTIFY && len >= 2) { lastNotifyCode = d[1]; lastNotifyMs = millis(); }

    if (type == T_NOTIFY && cmd == C_NOTIFY_STAT && len >= 2)
    {
        const char *t = evText(d[1]);
        if (t) addEvent(t);
        if (d[1] == EV_DELETE_DONE || d[1] == EV_LEARN_SUCCESS)
            vmupSimple(CMD_GET_STATUS, 0);
    }
    else if (type == T_ACK && cmd == CMD_GET_STATUS && len >= 4)
    {
        static int pW = -9, pC = -9, pF = -9;
        bool changed = (pW != d[1]) || (pC != d[2]) || (pF != d[3]);
        pW = d[1]; pC = d[2]; pF = d[3];
        st.wakeLearned = d[1];
        st.cmdLearned  = d[2];
        st.freeSlots   = d[3];
        st.moduleAlive = true;
        if (changed)
        {
            char buf[64];
            snprintf(buf, sizeof(buf), "Status: wake=%d slots=%d/8 free=%d", d[1], d[2], d[3]);
            addEvent(buf);
        }
    }
    else if (type == T_CMD_UP && cmd == C_ASR_RESULT && len >= 7)
    {
        // Language-neutral id: 0 = wake word, 1..8 = user slot.
        uint32_t id = d[0] | (d[1] << 8) | (d[2] << 16) | ((uint32_t)d[3] << 24);
        uint8_t score = d[6];
        char buf[64];
        if (id <= 8)
        {
            const char *label = ID_LABEL[id];
            snprintf(buf, sizeof(buf), "%s (score %u)", label, score);
            st.lastId = label;
            setBanner(label, 2500, MODE_IDLE);
            queueAction((uint8_t)id);   // user hook runs from loop()
        }
        else
        {
            snprintf(buf, sizeof(buf), "Unknown id %u (score %u)", id, score);
        }
        addEvent(buf);
    }
}

static void vmupRxByte(uint8_t c)
{
    static uint16_t sum = 0;
    switch (rs)
    {
    case RS_H0: rs = (c == VMUP_HEAD0) ? RS_H1 : RS_H0; break;
    case RS_H1: rs = (c == VMUP_HEAD1) ? RS_L0 : RS_H0; break;
    case RS_L0: rxLen = c; rs = RS_L1; break;
    case RS_L1: rxLen |= (uint16_t)c << 8; if (rxLen > 20) rs = RS_H0; else rs = RS_TYPE; break;
    case RS_TYPE: rxType = c; sum = c; rs = RS_CMD; break;
    case RS_CMD: rxCmd = c; sum += c; rs = RS_SEQ; break;
    case RS_SEQ: sum += c; rs = (rxLen == 0) ? RS_CK0 : RS_DATA; rxDataPos = 0; break;
    case RS_DATA: rxDat[rxDataPos++] = c; sum += c; if (rxDataPos >= rxLen) rs = RS_CK0; break;
    case RS_CK0: rxCk = c; rs = RS_CK1; break;
    case RS_CK1:
        rxCk |= (uint16_t)c << 8;
        rs = ((uint16_t)sum == rxCk) ? RS_TAIL : RS_H0;
        break;
    case RS_TAIL:
        if (c == VMUP_TAIL) handleFrame(rxType, rxCmd, rxDat, rxLen);
        rs = RS_H0;
        break;
    }
}

// ---------------------------------------------------------------- HTML
static const char INDEX_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html><html lang="en"><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>ASR Learning Studio</title><style>
body{font-family:system-ui,Arial;background:#12161d;color:#e8edf4;margin:0;padding:16px}
h1{font-size:1.3em}.card{background:#1c222c;border-radius:12px;padding:14px;margin:10px 0}
button{background:#2f81f7;color:#fff;border:0;border-radius:8px;padding:10px 14px;font-size:1em;margin:4px 6px 4px 0;cursor:pointer}
button.warn{background:#b62324}.slot{display:flex;justify-content:space-between;align-items:center;border-bottom:1px solid #2b3442;padding:8px 0}
#banner{font-size:1.5em;font-weight:bold;text-align:center;padding:14px;border-radius:10px;background:#243040;min-height:1.4em}
#banner.speak{background:#b8860b;color:#fff}
#log{font-size:.85em;color:#9fb0c3;max-height:220px;overflow-y:auto}
.st{color:#7ee787}
</style></head><body>
<h1>&#127908; ASR Learning Studio</h1>
<div class="card"><div id="banner">...</div>
<div style="text-align:center;margin-top:8px;font-size:.9em" id="stat">...</div></div>
<div class="card"><b>Wake word</b><br>
<button onclick="cmd('learn_wake')">&#128214; Learn wake word</button></div>
<div class="card"><b>Command slots</b><div id="slots"></div>
<button class="warn" onclick="if(confirm('Delete all learned entries?'))cmd('delete_all')">&#128465; Delete all learned entries</button>
<button class="warn" onclick="cmd('exit')">&#9209; Exit learning mode</button></div>
<div class="card"><b>Events</b><div id="log"></div></div>
<script>
let since=0;
function cmd(c,s){fetch('/api/cmd?what='+c+(s!==undefined?('&slot='+s):'')).then(r=>r.json()).then(j=>{if(j.err)addLocal(j.msg||'Error')})}
function addLocal(t){const l=document.getElementById('log');l.innerHTML='<div>'+t+'</div>'+l.innerHTML}
function tick(){
 fetch('/api/state').then(r=>r.json()).then(j=>{
  document.getElementById('stat').innerHTML=
   'Module: <span class="st">'+(j.module?'present':'no signal')+'</span> &nbsp; Wake word: '+
   (j.wake?'registered':'-')+' &nbsp; Slots used: '+j.cmd+'/8 &nbsp; free: '+j.free;
  let h='';for(let i=0;i<8;i++){h+='<div class="slot"><span>slot'+(i+1)+'</span><button onclick="cmd(\'learn_cmd\','+i+')">Learn</button></div>'}
  document.getElementById('slots').innerHTML=h;
  const b=document.getElementById('banner');b.textContent=j.banner;b.className=j.listening?'speak':'';
 }).catch(()=>{document.getElementById('stat').innerHTML='Host not reachable';});
 fetch('/api/events?since='+since).then(r=>r.json()).then(j=>{
  if(j.events){j.events.reverse().forEach(addLocal);if(j.events.length)since=j.events[j.events.length-1].id;}
 }).catch(()=>{});
}
setInterval(tick,800);tick();
</script></body></html>)rawliteral";

// ---------------------------------------------------------------- HTTP
static void handleIndex() { server.send_P(200, "text/html", INDEX_HTML); }

static void handleCmd()
{
    String what = server.arg("what");
    if (what == "learn_wake")      vmupSimple(CMD_LEARN_WAKE, 0);
    else if (what == "learn_cmd")  vmupSimple(CMD_LEARN_CMD, (uint8_t)server.arg("slot").toInt());
    else if (what == "delete_all") vmupSimple(CMD_DELETE_ALL, 0);
    else if (what == "exit")       vmupSimple(CMD_EXIT_LEARN, 0);
    else if (what == "status")     vmupSimple(CMD_GET_STATUS, 0);
    else { server.send(400, "application/json", "{\"err\":1}"); return; }
    server.send(200, "application/json", "{\"err\":0,\"msg\":\"Command sent\"}");
}

static void handleState()
{
    bool expired = st.bannerUntil && millis() > st.bannerUntil;
    String b = expired ? String("Ready") : st.banner;
    String j = "{\"module\":" + String(st.moduleAlive ? "true" : "false") +
               ",\"wake\":" + String(st.wakeLearned > 0 ? "true" : "false") +
               ",\"cmd\":" + String(max(st.cmdLearned, 0)) +
               ",\"free\":" + String(max(st.freeSlots, 0)) +
               ",\"listening\":" + String(st.mode == MODE_LISTENING && !expired ? "true" : "false") +
               ",\"banner\":\"" + b + "\"}";
    server.send(200, "application/json", j);
}

static void handleEvents()
{
    uint32_t since = server.arg("since").toInt();
    String j = "{\"events\":[";
    bool first = true;
    for (uint8_t i = 0; i < evtCount; i++)
    {
        uint8_t idx = (evtHead + 24 - evtCount + i) % 24;
        if (events[idx].id > since)
        {
            if (!first) j += ",";
            first = false;
            j += "{\"id\":" + String(events[idx].id) + ",\"text\":\"" + String(events[idx].text) + "\"}";
        }
    }
    j += "]}";
    server.send(200, "application/json", j);
}

// ---------------------------------------------------------------- Setup
void setup()
{
    auto cfg = M5.config();
    M5.begin(cfg);
    Serial.begin(115200);
    ASR_SERIAL.begin(ASR_UART_BAUD, SERIAL_8N1, ASR_UART_RX, ASR_UART_TX);

    Serial.println("\n=== ASR Learning Firmware ===");

    // Access point only — no station mode, no scanning, no stored credentials.
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID, AP_PASS);
    dns.start(53, "*", WiFi.softAPIP());   // captive-portal DNS
    Serial.printf("AP up: %s / %s  IP=%s\n", AP_SSID, AP_PASS,
                  WiFi.softAPIP().toString().c_str());

    server.on("/", HTTP_GET, handleIndex);
    server.on("/api/cmd", HTTP_GET, handleCmd);
    server.on("/api/state", HTTP_GET, handleState);
    server.on("/api/events", HTTP_GET, handleEvents);
    server.onNotFound([]() {
        String u = server.uri();
        if (u.indexOf("generate_204") >= 0 || u.indexOf("hotspot-detect") >= 0 ||
            u.indexOf("connecttest") >= 0 || u.indexOf("ncsi") >= 0)
        {
            // Captive-portal detection probes -> send the user to the UI.
            server.sendHeader("Location", "http://" + WiFi.softAPIP().toString() + "/", true);
            server.send(302, "text/plain", "");
            return;
        }
        handleIndex();
    });
    server.begin();

    drawScreen();                 // AP name, password, IP visible without serial
    setBanner("Ready", 0, MODE_IDLE);
    addEvent("System started");
    vmupSimple(CMD_GET_STATUS, 0);
}

void loop()
{
    server.handleClient();
    dns.processNextRequest();

    while (ASR_SERIAL.available()) vmupRxByte((uint8_t)ASR_SERIAL.read());

    // Run user actions queued by recognition results — main loop context,
    // never an interrupt or web handler.
    while (aqOut != aqIn)
    {
        uint8_t id = actionQueue[aqOut++ % 16];
        ID_ACTION[id]();
    }

    // Module heartbeat: ask for status every 10 s.
    static uint32_t lastPoll = 0;
    if (millis() - lastPoll > 10000)
    {
        lastPoll = millis();
        vmupSimple(CMD_GET_STATUS, 0);
    }

    // Redraw when a timed banner expires.
    static bool wasExpired = false;
    bool exp = st.bannerUntil && millis() > st.bannerUntil;
    if (exp && !wasExpired) setBanner("Ready", 0, MODE_IDLE);
    wasExpired = exp;

    M5.update();
}
