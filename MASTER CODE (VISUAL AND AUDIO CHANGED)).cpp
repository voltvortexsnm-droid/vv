#include <WiFi.h>
#include <esp_now.h>
#include <ESPAsyncWebServer.h>
#include <AsyncTCP.h>
#include <ArduinoJson.h>

// --- Configuration ---
const char* ssid = "Home";
const char* password = "Onepieceisreal"; 

uint8_t slaveMacAddress[] = {0x8C, 0x94, 0xDF, 0x8F, 0x3F, 0xCC};
const int relayPins[8] = {13, 12, 14, 27, 26, 25, 33, 32};

AsyncWebServer server(80);
AsyncWebSocket ws("/ws");

unsigned long lastSlavePing = 0;
bool slaveConnected = false;
unsigned long lastStatusUpdate = 0;

typedef struct struct_message {
  int relayNum; 
  int action;   
} struct_message;

struct_message myData;
esp_now_peer_info_t peerInfo;

void OnDataRecv(const esp_now_recv_info_t *recvInfo, const uint8_t *incomingData, int len) {
  if (memcmp(recvInfo->src_addr, slaveMacAddress, 6) == 0) {
    lastSlavePing = millis();
    if (!slaveConnected) {
      slaveConnected = true;
    }
  }
}

void handleWebSocketMessage(void *arg, uint8_t *data, size_t len) {
  AwsFrameInfo *info = (AwsFrameInfo*)arg;
  if (info->final && info->index == 0 && info->len == len && info->opcode == WS_TEXT) {
    data[len] = 0;
    String message = (char*)data;
    
    StaticJsonDocument<200> doc;
    DeserializationError error = deserializeJson(doc, message);
    if (error) return;

    int targetBoard = doc["board"]; 
    int relayNum = doc["relay"];    
    int action = doc["action"];     

    if (targetBoard == 1) {
      digitalWrite(relayPins[relayNum], action);
    } 
    else if (targetBoard == 2) {
      myData.relayNum = relayNum;
      myData.action = action;
      esp_now_send(slaveMacAddress, (uint8_t *) &myData, sizeof(myData));
    }
  }
}

void onEvent(AsyncWebSocket *server, AsyncWebSocketClient *client, AwsEventType type,
             void *arg, uint8_t *data, size_t len) {
  if (type == WS_EVT_DATA) {
    handleWebSocketMessage(arg, data, len);
  }
}

// --- Dynamic Audio & Synchronized Matrix Web Logic ---
const char script_js[] PROGMEM = 
"var gateway = 'ws://' + window.location.hostname + '/ws';\n"
"var websocket;\n"
"var audioCtx = null;\n"
"var ambientOsc1 = null;\n"
"var ambientOsc2 = null;\n"
"var ambientGain = null;\n"
"\n"
"var pinStates = new Array(16).fill(0);\n"
"var pinCurrentHeights = new Array(16).fill(0);\n"
"\n"
"function getAudioContext() {\n"
"    if (!audioCtx) {\n"
"        audioCtx = new (window.AudioContext || window.webkitAudioContext)();\n"
"    }\n"
"    if (audioCtx.state === 'suspended') {\n"
"        audioCtx.resume();\n"
"    }\n"
"    return audioCtx;\n"
"}\n"
"\n"
"function startAmbientHum() {\n"
"    try {\n"
"        var ctx = getAudioContext();\n"
"        if (ambientOsc1) return;\n"
"        ambientGain = ctx.createGain();\n"
"        ambientGain.gain.setValueAtTime(0.012, ctx.currentTime);\n"
"        ambientGain.connect(ctx.destination);\n"
"        \n"
"        ambientOsc1 = ctx.createOscillator();\n"
"        ambientOsc1.type = 'sine';\n"
"        ambientOsc1.frequency.setValueAtTime(110.00, ctx.currentTime);\n"
"        ambientOsc1.connect(ambientGain);\n"
"        \n"
"        ambientOsc2 = ctx.createOscillator();\n"
"        ambientOsc2.type = 'sine';\n"
"        ambientOsc2.frequency.setValueAtTime(165.00, ctx.currentTime);\n"
"        ambientOsc2.connect(ambientGain);\n"
"        \n"
"        ambientOsc1.start();\n"
"        ambientOsc2.start();\n"
"        \n"
"        setInterval(function() {\n"
"            if(ambientGain) {\n"
"                var now = ctx.currentTime;\n"
"                ambientGain.gain.linearRampToValueAtTime(0.008 + Math.sin(now * 0.4) * 0.004, now + 2);\n"
"            }\n"
"        }, 2000);\n"
"    } catch(e) {}\n"
"}\n"
"\n"
"function playSynth(type) {\n"
"    try {\n"
"        var ctx = getAudioContext();\n"
"        var now = ctx.currentTime;\n"
"        if (type === 'solenoid') {\n"
"            var oscTine = ctx.createOscillator();\n"
"            var oscBody = ctx.createOscillator();\n"
"            var gainTine = ctx.createGain();\n"
"            var gainBody = ctx.createGain();\n"
"            oscTine.connect(gainTine); gainTine.connect(ctx.destination);\n"
"            oscBody.connect(gainBody); gainBody.connect(ctx.destination);\n"
"            oscTine.type = 'sine'; oscTine.frequency.setValueAtTime(880, now);\n"
"            gainTine.gain.setValueAtTime(0.06, now);\n"
"            gainTine.gain.exponentialRampToValueAtTime(0.0001, now + 0.15);\n"
"            oscBody.type = 'sine'; oscBody.frequency.setValueAtTime(440, now);\n"
"            gainBody.gain.setValueAtTime(0.04, now);\n"
"            gainBody.gain.exponentialRampToValueAtTime(0.0001, now + 0.45);\n"
"            oscTine.start(now); oscTine.stop(now + 0.2);\n"
"            oscBody.start(now); oscBody.stop(now + 0.5);\n"
"        } else {\n"
"            var osc = ctx.createOscillator(); var gainNode = ctx.createGain();\n"
"            osc.connect(gainNode); gainNode.connect(ctx.destination);\n"
"            if (type === 'hover') {\n"
"                osc.type = 'sine'; osc.frequency.setValueAtTime(987.77, now);\n"
"                gainNode.gain.setValueAtTime(0.008, now); gainNode.gain.exponentialRampToValueAtTime(0.0001, now + 0.05);\n"
"                osc.start(now); osc.stop(now + 0.05);\n"
"            } else if (type === 'click') {\n"
"                osc.type = 'sine'; osc.frequency.setValueAtTime(523.25, now);\n"
"                gainNode.gain.setValueAtTime(0.04, now); gainNode.gain.exponentialRampToValueAtTime(0.0001, now + 0.12);\n"
"                osc.start(now); osc.stop(now + 0.12);\n"
"            } else if (type === 'toggleOn') {\n"
"                osc.type = 'sine'; osc.frequency.setValueAtTime(587.33, now); osc.frequency.exponentialRampToValueAtTime(880, now + 0.2);\n"
"                gainNode.gain.setValueAtTime(0.03, now); gainNode.gain.exponentialRampToValueAtTime(0.0001, now + 0.2);\n"
"                osc.start(now); osc.stop(now + 0.2);\n"
"            } else if (type === 'toggleOff') {\n"
"                osc.type = 'sine'; osc.frequency.setValueAtTime(880, now); osc.frequency.exponentialRampToValueAtTime(587.33, now + 0.2);\n"
"                gainNode.gain.setValueAtTime(0.03, now); gainNode.gain.exponentialRampToValueAtTime(0.0001, now + 0.2);\n"
"                osc.start(now); osc.stop(now + 0.2);\n"
"            } else if (type === 'fire') {\n"
"                osc.type = 'sine'; osc.frequency.setValueAtTime(440, now); osc.frequency.exponentialRampToValueAtTime(1320, now + 0.5);\n"
"                gainNode.gain.setValueAtTime(0.05, now); gainNode.gain.linearRampToValueAtTime(0.0001, now + 0.55);\n"
"                osc.start(now); osc.stop(now + 0.55);\n"
"            } else if (type === 'reset') {\n"
"                osc.type = 'sine'; osc.frequency.setValueAtTime(659.25, now); osc.frequency.setValueAtTime(493.88, now + 0.1);\n"
"                gainNode.gain.setValueAtTime(0.04, now); gainNode.gain.exponentialRampToValueAtTime(0.0001, now + 0.25);\n"
"                osc.start(now); osc.stop(now + 0.25);\n"
"            }\n"
"        }\n"
"    } catch(e) {}\n"
"}\n"
"\n"
"function unlockAudio() {\n"
"    getAudioContext();\n"
"    startAmbientHum();\n"
"}\n"
"\n"
"window.addEventListener('load', function() {\n"
"    initWS();\n"
"    initMorphingPhysics();\n"
"    init3DViewer();\n"
"    buildUI('master-relays', 1);\n"
"    buildUI('slave-relays', 2);\n"
"    buildGrid();\n"
"    \n"
"    document.querySelectorAll('button, .grid-pixel, .switch').forEach(function(el) {\n"
"        el.addEventListener('mouseenter', function() { playSynth('hover'); });\n"
"    });\n"
"});\n"
"\n"
"function initWS() {\n"
"    websocket = new WebSocket(gateway);\n"
"    websocket.onopen = function() {\n"
"        document.getElementById('master-status').className = 'badge connected';\n"
"        document.getElementById('master-status').innerText = 'MASTER ACTIVE';\n"
"    };\n"
"    websocket.onclose = function() {\n"
"        document.getElementById('master-status').className = 'badge disconnected';\n"
"        document.getElementById('master-status').innerText = 'MASTER OFFLINE';\n"
"        setTimeout(initWS, 2000);\n"
"    };\n"
"    websocket.onmessage = function(event) {\n"
"        var data = JSON.parse(event.data);\n"
"        if (data.type === 'status') {\n"
"            var sb = document.getElementById('slave-status');\n"
"            if (data.slaveConnected) {\n"
"                sb.className = 'badge connected'; sb.innerText = 'NODE LINKED';\n"
"            } else {\n"
"                sb.className = 'badge disconnected'; sb.innerText = 'NODE OFFLINE';\n"
"            }\n"
"        }\n"
"    };\n"
"}\n"
"\n"
"function sendCommand(board, relay, action) {\n"
"    websocket.send(JSON.stringify({ 'board': board, 'relay': relay, 'action': action }));\n"
"}\n"
"\n"
"function buildUI(containerId, boardNum) {\n"
"    var container = document.getElementById(containerId);\n"
"    var offset = (boardNum === 1) ? 0 : 8;\n"
"    for (var i = 0; i < 8; i++) {\n"
"        var displayNum = i + 1 + offset;\n"
"        container.innerHTML += \n"
"            '<div class=\"relay-item\">' +\n"
"                '<span>UNIT ' + displayNum + '</span>' +\n"
"                '<div class=\"control-group\">' +\n"
"                    '<button class=\"btn-pop\" onmouseenter=\"playSynth(\\'hover\\')\" onclick=\"playSynth(\\'solenoid\\'); syncFromUnitButton('+(displayNum-1)+', 1); sendCommand(' + boardNum + ', ' + i + ', 1)\">⚡</button>' +\n"
"                    '<label class=\"switch\" onmouseenter=\"playSynth(\\'hover\\')\">' +\n"
"                        '<input type=\"checkbox\" id=\"switch-' + (displayNum-1) + '\" onchange=\"playSynth(this.checked ? \\'solenoid\\' : \\'toggleOff\\'); syncFromUnitSwitch('+(displayNum-1)+', this.checked?1:0); sendCommand(' + boardNum + ', ' + i + ', this.checked ? 1 : 0)\">' +\n"
"                        '<span class=\"slider\"></span>' +\n"
"                    '</label>' +\n"
"                '</div>' +\n"
"            '</div>';\n"
"    }\n"
"}\n"
"\n"
"function buildGrid() {\n"
"    var grid = document.getElementById('pixelGrid');\n"
"    for (var i = 0; i < 16; i++) {\n"
"        grid.innerHTML += '<div class=\"grid-pixel\" id=\"pixel-' + i + '\" onmouseenter=\"playSynth(\\'hover\\')\" onclick=\"playSynth(\\'click\\'); togglePixel(' + i + ')\"></div>';\n"
"    }\n"
"}\n"
"\n"
"function togglePixel(index) {\n"
"    var pixel = document.getElementById('pixel-' + index);\n"
"    pixel.classList.toggle('active');\n"
"    var activeState = pixel.classList.contains('active') ? 1 : 0;\n"
"    \n"
"    pinStates[index] = activeState;\n"
"    \n"
"    var targetSwitch = document.getElementById('switch-' + index);\n"
"    if(targetSwitch) targetSwitch.checked = (activeState === 1);\n"
"    \n"
"    var b = (index < 8) ? 1 : 2;\n"
"    var r = (index < 8) ? index : (index - 8);\n"
"    sendCommand(b, r, activeState);\n"
"}\n"
"\n"
"function syncFromUnitSwitch(index, state) {\n"
"    pinStates[index] = state;\n"
"    var pixel = document.getElementById('pixel-' + index);\n"
"    if(pixel) {\n"
"        if(state === 1) pixel.classList.add('active');\n"
"        else pixel.classList.remove('active');\n"
"    }\n"
"}\n"
"\n"
"function syncFromUnitButton(index, state) {\n"
"    pinStates[index] = state;\n"
"    var pixel = document.getElementById('pixel-' + index);\n"
"    if(pixel) pixel.classList.add('active');\n"
"    var targetSwitch = document.getElementById('switch-' + index);\n"
"    if(targetSwitch) targetSwitch.checked = true;\n"
"}\n"
"\n"
"function clearGrid() {\n"
"    playSynth('reset');\n"
"    for (var i = 0; i < 16; i++) {\n"
"        document.getElementById('pixel-' + i).classList.remove('active');\n"
"        var ts = document.getElementById('switch-' + i);\n"
"        if(ts) ts.checked = false;\n"
"        pinStates[i] = 0;\n"
"        var b = (i < 8) ? 1 : 2; var r = (i < 8) ? i : (i - 8);\n"
"        sendCommand(b, r, 0);\n"
"    }\n"
"}\n"
"\n"
"function applyShape(shapeType) {\n"
"    for(var i=0; i<16; i++){\n"
"        document.getElementById('pixel-' + i).classList.remove('active');\n"
"        var ts = document.getElementById('switch-' + i);\n"
"        if(ts) ts.checked = false;\n"
"        pinStates[i] = 0;\n"
"    }\n"
"    \n"
"    setTimeout(function() {\n"
"        playSynth('toggleOn');\n"
"        var targets = (shapeType === 'x') ? [0, 3, 5, 6, 9, 10, 12, 15] : [0, 1, 2, 3, 4, 7, 8, 11, 12, 13, 14, 15];\n"
"        targets.forEach(function(idx) { \n"
"            document.getElementById('pixel-' + idx).classList.add('active');\n"
"            var ts = document.getElementById('switch-' + idx);\n"
"            if(ts) ts.checked = true;\n"
"            pinStates[idx] = 1;\n"
"        });\n"
"    }, 180);\n"
"}\n"
"\n"
"function firePattern() {\n"
"    playSynth('fire');\n"
"    document.getElementById('simulation-card-view').scrollIntoView({ behavior: 'smooth' });\n"
"    \n"
"    var active = [];\n"
"    for (var i = 0; i < 16; i++) { \n"
"        if (document.getElementById('pixel-' + i).classList.contains('active')) {\n"
"            active.push(i);\n"
"        }\n"
"    }\n"
"    \n"
"    pinStates.fill(0);\n"
"    for(var i=0; i<16; i++){\n"
"        var ts = document.getElementById('switch-' + i);\n"
"        if(ts) ts.checked = false;\n"
"    }\n"
"    \n"
"    active.forEach(function(pixelIndex, idx) {\n"
"        setTimeout(function() {\n"
"            pinStates[pixelIndex] = 1;\n"
"            var ts = document.getElementById('switch-' + pixelIndex);\n"
"            if(ts) ts.checked = true;\n"
"            playSynth('solenoid');\n"
"            var b = (pixelIndex < 8) ? 1 : 2; var r = (pixelIndex < 8) ? pixelIndex : (pixelIndex - 8);\n"
"            sendCommand(b, r, 1);\n"
"        }, idx * 75);\n"
"    });\n"
"}\n"
"\n"
"// --- Proportional Balanced Isometric 3D Actuator Rendering Engine ---\n"
"function init3DViewer() {\n"
"    var canvas = document.getElementById('stencil3DCanvas');\n"
"    if(!canvas) return;\n"
"    var ctx = canvas.getContext('2d');\n"
"    \n"
"    function renderLoop() {\n"
"        ctx.clearRect(0, 0, canvas.width, canvas.height);\n"
"        \n"
"        var isoX = canvas.width / 2;\n"
"        var isoY = canvas.height / 2 + 15;\n"
"        \n"
"        // Shrunk brown box boundary constraints to tightly hug the 4x4 array ratio matrix\n"
"        var baseW = 95;\n"
"        var thickness = 10;\n"
"        \n"
"        // Base shadow profile\n"
"        ctx.fillStyle = '#9e7343'; \n"
"        ctx.beginPath();\n"
"        ctx.moveTo(isoX - baseW, isoY);\n"
"        ctx.lineTo(isoX, isoY + baseW/2);\n"
"        ctx.lineTo(isoX + baseW, isoY);\n"
"        ctx.lineTo(isoX + baseW, isoY + thickness);\n"
"        ctx.lineTo(isoX, isoY + baseW/2 + thickness);\n"
"        ctx.lineTo(isoX - baseW, isoY + thickness);\n"
"        ctx.closePath();\n"
"        ctx.fill();\n"
"        \n"
"        // Top surface face plate \n"
"        ctx.fillStyle = '#cda26f';\n"
"        ctx.beginPath();\n"
"        ctx.moveTo(isoX - baseW, isoY);\n"
"        ctx.lineTo(isoX, isoY - baseW/2);\n"
"        ctx.lineTo(isoX + baseW, isoY);\n"
"        ctx.lineTo(isoX, isoY + baseW/2);\n"
"        ctx.closePath();\n"
"        ctx.fill();\n"
"        \n"
"        // Adjusted matrix gap calculations matching the base dimension alterations\n"
"        var gap = 36;\n"
"        var originX = isoX;\n"
"        var originY = isoY;\n"
"        \n"
"        // Matrix Core Cavities\n"
"        for (var row = 0; row < 4; row++) {\n"
"            for (var col = 0; col < 4; col++) {\n"
"                var px = originX + (col - row) * (gap * 0.5);\n"
"                var py = originY + (col + row) * (gap * 0.25) - (gap * 0.38);\n"
"                \n"
"                ctx.fillStyle = '#5c3d1d';\n"
"                ctx.beginPath();\n"
"                ctx.ellipse(px, py, 7, 3.5, 0, 0, Math.PI * 2);\n"
"                ctx.fill();\n"
"            }\n"
"        }\n"
"        \n"
"        // Realtime Actuator Pins\n"
"        for (var row = 0; row < 4; row++) {\n"
"            for (var col = 0; col < 4; col++) {\n"
"                var index = row * 4 + col;\n"
"                \n"
"                pinCurrentHeights[index] += (pinStates[index] - pinCurrentHeights[index]) * 0.25;\n"
"                \n"
"                var px = originX + (col - row) * (gap * 0.5);\n"
"                var py = originY + (col + row) * (gap * 0.25) - (gap * 0.38);\n"
"                \n"
"                var maxTravel = 15;\n"
"                var h = pinCurrentHeights[index] * maxTravel;\n"
"                var pinTopY = py - h;\n"
"                \n"
"                if (h > 0.5) {\n"
"                    ctx.fillStyle = '#e0e0dc';\n"
"                    ctx.fillRect(px - 3.5, pinTopY, 7, h);\n"
"                    \n"
"                    var capGrad = ctx.createRadialGradient(px - 1, pinTopY, 0, px, pinTopY, 3.5);\n"
"                    capGrad.addColorStop(0, '#ffffff');\n"
"                    capGrad.addColorStop(1, '#a6a69e');\n"
"                    \n"
"                    ctx.fillStyle = capGrad;\n"
"                    ctx.beginPath();\n"
"                    ctx.ellipse(px, pinTopY, 3.5, 1.8, 0, 0, Math.PI * 2);\n"
"                    ctx.fill();\n"
"                } else {\n"
"                    ctx.fillStyle = '#ffffff';\n"
"                    ctx.beginPath();\n"
"                    ctx.ellipse(px, py, 3.5, 1.8, 0, 0, Math.PI * 2);\n"
"                    ctx.fill();\n"
"                }\n"
"            }\n"
"        }\n"
"        requestAnimationFrame(renderLoop);\n"
"    }\n"
"    renderLoop();\n"
"}\n"
"\n"
"function initMorphingPhysics() {\n"
"    var canvas = document.getElementById('particleCanvas'); var ctx = canvas.getContext('2d');\n"
"    var pts = []; var num = 55;\n"
"    function resize() { canvas.width = window.innerWidth; canvas.height = window.innerHeight; }\n"
"    window.addEventListener('resize', resize); resize();\n"
"    for(var i=0; i<num; i++){\n"
"        var side = Math.random() > 0.5 ? 'left' : 'right';\n"
"        pts.push({\n"
"            x: Math.random() * canvas.width, y: Math.random() * canvas.height, r: Math.random() * 8 + 3,\n"
"            vx: (Math.random() - 0.5) * 2, vy: (Math.random() - 0.5) * 2, side: side, wobble: Math.random() * 100\n"
"        });\n"
"    }\n"
"    function animate() {\n"
"        ctx.clearRect(0, 0, canvas.width, canvas.height);\n"
"        var scrollY = window.scrollY || document.documentElement.scrollTop;\n"
"        var triggerThreshold = window.innerHeight * 0.15;\n"
"        var isScrolledDown = scrollY > triggerThreshold;\n"
"        ctx.fillStyle = 'rgba(17, 17, 17, 0.75)';\n"
"        for(var i=0; i<num; i++){\n"
"            var p = pts[i];\n"
"            if(!isScrolledDown) {\n"
"                p.x += p.vx; p.y += p.vy;\n"
"                if(p.x < 0 || p.x > canvas.width) p.vx *= -1;\n"
"                if(p.y < 0 || p.y > canvas.height) p.vy *= -1;\n"
"            } else {\n"
"                var targetX = p.side === 'left' ? (p.wobble % 60) + 15 : canvas.width - (p.wobble % 60) - 15;\n"
"                p.x += (targetX - p.x) * 0.1; p.y += Math.abs(p.vy) + 2.5; p.wobble += 0.03;\n"
"                if(p.y > canvas.height + 10) p.y = -10;\n"
"            }\n"
"            var renderX = p.x; if(isScrolledDown) { renderX += Math.sin(p.wobble) * 4; }\n"
"            ctx.beginPath(); ctx.arc(renderX, p.y, p.r, 0, Math.PI*2); ctx.fill();\n"
"        }\n"
"        requestAnimationFrame(animate);\n"
"    }\n"
"    animate();\n"
"}";

// --- Minimalist UI ---
const char index_html[] PROGMEM = 
"<!DOCTYPE html>\n"
"<html lang=\"en\">\n"
"<head>\n"
"    <meta charset=\"UTF-8\">\n"
"    <meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\">\n"
"    <title>VOLT VORTEX OS</title>\n"
"    <style>\n"
"        :root {\n"
"            --bg-color: #e5e5e0;\n"
"            --text-dark: #111111;\n"
"            --text-muted: #666666;\n"
"            --card-solid: #f0f0eb;\n"
"            --accent: #ff2a54;\n"
"            --border: #111111;\n"
"        }\n"
"        * { box-sizing: border-box; margin: 0; padding: 0; font-family: monospace, monospace; border-radius: 0 !important; }\n"
"        body { background-color: var(--bg-color); color: var(--text-dark); overflow-x: hidden; scroll-behavior: smooth; }\n"
"        canvas#particleCanvas { position: fixed; top: 0; left: 0; width: 100vw; height: 100vh; z-index: 1; pointer-events: none; }\n"
"        \n"
"        .hero-section { position: relative; width: 100vw; height: 100vh; display: flex; flex-direction: column; justify-content: center; padding: 0 10%; z-index: 2; }\n"
"        .hero-section tag { font-size: 14px; font-weight: bold; color: var(--text-muted); margin-bottom: 16px; display: block; text-transform: uppercase; letter-spacing: 2px; }\n"
"        .hero-section h1 { font-size: 4.5vw; font-weight: 900; line-height: 1.1; max-width: 850px; letter-spacing: -1px; text-transform: uppercase; color: var(--text-dark); border-left: 6px solid var(--border); padding-left: 20px; }\n"
"        .hero-section p.mission-statement { font-size: 16px; font-weight: bold; line-height: 1.5; max-width: 650px; margin-top: 24px; color: var(--text-muted); border-left: 6px solid var(--accent); padding-left: 20px; }\n"
"        \n"
"        .cta-btn { margin-top: 48px; align-self: flex-start; padding: 16px 32px; background: var(--text-dark); color: var(--bg-color); border: 2px solid var(--border); font-size: 14px; font-weight: bold; cursor: pointer; text-transform: uppercase; transition: transform 0.1s, box-shadow 0.1s; box-shadow: 6px 6px 0px var(--border); }\n"
"        .cta-btn:hover { transform: translate(-2px, -2px); box-shadow: 8px 8px 0px var(--border); }\n"
"        .cta-btn:active { transform: translate(4px, 4px); box-shadow: 0px 0px 0px var(--border); }\n"
"        \n"
"        .app-wrapper { position: relative; z-index: 2; width: 100vw; display: grid; grid-template-columns: 1fr 1.3fr; border-top: 3px solid var(--border); background: var(--bg-color); }\n"
"        @media(max-width: 1024px) { .app-wrapper { grid-template-columns: 1fr; } }\n"
"        \n"
"        .presentation-panel { padding: 60px 8%; border-right: 3px solid var(--border); display: flex; flex-direction: column; gap: 40px; }\n"
"        .section-header h2 { font-size: 28px; font-weight: 900; text-transform: uppercase; letter-spacing: -0.5px; }\n"
"        .section-header p { color: var(--text-muted); font-size: 14px; margin-top: 6px; }\n"
"        \n"
"        .team-card { background: var(--card-solid); border: 2px solid var(--border); padding: 24px; box-shadow: 6px 6px 0px var(--border); }\n"
"        .team-meta { font-size: 12px; font-weight: bold; text-transform: uppercase; color: var(--accent); letter-spacing: 1px; margin-bottom: 10px; }\n"
"        .team-card h3 { font-size: 20px; font-weight: bold; text-transform: uppercase; margin-bottom: 8px; }\n"
"        .team-card p { font-size: 14px; color: var(--text-dark); line-height: 1.4; }\n"
"        .quote-highlight { font-style: normal; font-weight: bold; border-left: 3px solid var(--accent); padding-left: 12px; margin: 16px 0; color: var(--text-dark); text-transform: uppercase; font-size: 13px; }\n"
"        \n"
"        .sim-container { margin-top: 12px; border: 2px dashed var(--border); background: #dadad4; display: flex; justify-content: center; align-items: center; padding: 15px 10px; position: relative; }\n"
"        .sim-label { position: absolute; top: 6px; left: 8px; font-size: 10px; font-weight: bold; color: var(--text-muted); text-transform: uppercase; }\n"
"        \n"
"        .control-panel { padding: 60px 6%; display: flex; flex-direction: column; gap: 40px; }\n"
"        .status-header { display: flex; justify-content: space-between; align-items: center; background: var(--card-solid); border: 2px solid var(--border); padding: 20px; box-shadow: 6px 6px 0px var(--border); }\n"
"        .status-bar { display: flex; gap: 10px; }\n"
"        .badge { padding: 8px 16px; border: 2px solid var(--border); font-size: 12px; font-weight: bold; display: inline-flex; align-items: center; gap: 8px; background: #fff; }\n"
"        .badge::before { content:''; width: 8px; height: 8px; display: inline-block; border: 1px solid #111; }\n"
"        .connected { background: #fff; color: #111; border-color: var(--border); }\n"
"        .connected::before { background: #00ff00; }\n"
"        .disconnected { background: #fff; color: var(--text-muted); border-color: #aaa; }\n"
"        .disconnected::before { background: var(--accent); }\n"
"        \n"
"        .engine-grid { display: grid; grid-template-columns: 1fr 1fr; gap: 24px; }\n"
"        @media(max-width: 600px) { .engine-grid { grid-template-columns: 1fr; } }\n"
"        .panel-block { background: var(--card-solid); border: 2px solid var(--border); padding: 24px; box-shadow: 6px 6px 0px var(--border); }\n"
"        .panel-block h4 { font-size: 15px; font-weight: bold; margin-bottom: 20px; text-transform: uppercase; letter-spacing: 0.5px; border-bottom: 2px solid var(--border); padding-bottom: 6px; }\n"
"        \n"
"        .relay-item { display: flex; align-items: center; justify-content: space-between; background: #fff; border: 2px solid var(--border); padding: 12px 16px; margin-bottom: 12px; transition: transform 0.1s, box-shadow 0.1s; box-shadow: 4px 4px 0px var(--border); }\n"
"        .relay-item:hover { transform: translate(-1px, -1px); box-shadow: 5px 5px 0px var(--border); }\n"
"        \n"
"        .control-group { display: flex; align-items: center; gap: 16px; }\n"
"        .btn-pop { background: var(--text-dark); color: #fff; border: 2px solid var(--border); width: 32px; height: 32px; font-size: 12px; font-weight: bold; cursor: pointer; display: flex; align-items: center; justify-content: center; transition: transform 0.05s; }\n"
"        .btn-pop:hover { background: var(--accent); }\n"
"        .btn-pop:active { transform: scale(0.85); }\n"
"        \n"
"        .switch { position: relative; display: inline-block; width: 48px; height: 26px; border: 2px solid var(--border); cursor: pointer; }\n"
"        .switch input { opacity: 0; width: 0; height: 0; }\n"
"        .slider { position: absolute; cursor: pointer; top: 0; left: 0; right: 0; bottom: 0; background-color: #fff; transition: .15s; }\n"
"        .slider:before { position: absolute; content: \"\"; height: 18px; width: 18px; left: 2px; bottom: 2px; background-color: var(--border); transition: .15s; }\n"
"        input:checked + .slider { background-color: var(--accent); }\n"
"        input:checked + .slider:before { transform: translateX(22px); background-color: #fff; }\n"
"        \n"
"        .grid-4x4 { display: grid; grid-template-columns: repeat(4, 1fr); gap: 12px; margin: 20px 0; aspect-ratio: 1; }\n"
"        .grid-pixel { background: #fff; border: 2px solid var(--border); cursor: pointer; transition: background 0.1s, transform 0.05s; box-shadow: 3px 3px 0px var(--border); }\n"
"        .grid-pixel:hover { transform: translate(-1px, -1px); box-shadow: 4px 4px 0px var(--border); }\n"
"        .grid-pixel:active { transform: translate(2px, 2px); box-shadow: 0px 0px 0px var(--border); }\n"
"        .grid-pixel.active { background: var(--text-dark); box-shadow: inset 0 0 0 4px var(--card-solid); }\n"
"        \n"
"        .btn-action { width: 100%; background: var(--text-dark); color: #fff; border: 2px solid var(--border); padding: 16px; font-size: 13px; font-weight: bold; cursor: pointer; text-transform: uppercase; margin-top: 12px; transition: transform 0.1s, box-shadow 0.1s; box-shadow: 4px 4px 0px var(--border); }\n"
"        .btn-action:hover { background: #fff; color: var(--text-dark); transform: translate(-2px, -2px); box-shadow: 6px 6px 0px var(--border); }\n"
"        .btn-action:active { transform: translate(3px, 3px); box-shadow: 0px 0px 0px var(--border); }\n"
"        .btn-clear { background: transparent; color: var(--text-dark); margin-top: 10px; }\n"
"        \n"
"        .preset-group { display: grid; grid-template-columns: 1fr 1fr; gap: 12px; margin-top: 10px; }\n"
"        .btn-preset { background: #fff; border: 2px solid var(--border); padding: 12px; font-size: 12px; font-weight: bold; cursor: pointer; text-transform: uppercase; transition: transform 0.1s, box-shadow 0.1s; box-shadow: 4px 4px 0px var(--border); }\n"
"        .btn-preset:hover { background: var(--card-solid); transform: translate(-1px, -1px); box-shadow: 5px 5px 0px var(--border); }\n"
"        .btn-preset:active { transform: translate(3px, 3px); box-shadow: 0px 0px 0px var(--border); }\n"
"        \n"
"        .tribute-card { background: var(--text-dark); color: var(--bg-color); border: 2px solid var(--border); padding: 28px; margin-top: 20px; box-shadow: 6px 6px 0px var(--accent); }\n"
"        .tribute-meta { font-size: 11px; font-weight: 900; letter-spacing: 2px; color: var(--accent); margin-bottom: 12px; text-transform: uppercase; }\n"
"        .tribute-card p { font-size: 14px; line-height: 1.6; font-style: normal; text-transform: uppercase; font-weight: bold; border-left: 3px solid var(--bg-color); padding-left: 14px; }\n"
"    </style>\n"
"</head>\n"
"<body>\n"
"    <canvas id=\"particleCanvas\"></canvas>\n"
"    \n"
"    <section class=\"hero-section\">\n"
"        <tag>[ SYS // ARCHITECT ]</tag>\n"
"        <h1>VOLT VORTEX — SERVER</h1>\n"
"        <p class=\"mission-statement\">Robotic solutions that help preserve, promote, and enhance art, culture, and cultural heritage through technology.</p>\n"
"        <button class=\"cta-btn\" onclick=\"unlockAudio(); document.getElementById('appDashboard').scrollIntoView();\">EXECUTE MATRIX INTERFACE</button>\n"
"    </section>\n"
"    \n"
"    <main class=\"app-wrapper\" id=\"appDashboard\">\n"
"        <section class=\"presentation-panel\">\n"
"            <div class=\"section-header\">\n"
"                <h2>PROJECT ARCHITECTURE</h2>\n"
"                <p>SURFACE DRIVEN TACTILE STEPPER INSTRUMENTATION BALANCING LAYER LOSS.</p>\n"
"            </div>\n"
"            \n"
"            <div class=\"team-card\">\n"
"                <div class=\"team-meta\">MODULE 01 — SCHEMATIC SETUP</div>\n"
"                <h3>SOURISH</h3>\n"
"                <p>ORCHESTRATING THE STRUCTURAL DATA CONDUIT ARRAYS AND BACKEND PLATFORM SYNC MATRICES SYSTEMWIDE.</p>\n"
"            </div>\n"
"            \n"
"            <div class=\"team-card\">\n"
"                <div class=\"team-meta\">MODULE 02 — THE PHYSICAL GAP</div>\n"
"                <h3>NITHESH</h3>\n"
"                <p>IDENTIFYING CORE CORRELATION PROBLEMS WHERE SPATIAL SCHEMATICS ARE STRIPPED AWAY DUMBING DOWN RAW DATA LAYERS.</p>\n"
"                <div class=\"quote-highlight\">\"QUESTIONS IN LIEU OF VISUAL DIAGRAMS.\" REMOVING GRAPH STRUCTURE TRAINING OUT OF THE PIPELINE BY DROPPING GRAPHIC RENDERS ENTIRELY.</div>\n"
"                <p>BYPASSING TEXT LIMITATIONS DIRECTLY VIA REAL-TIME PHYSICAL SURFACE PIN DISPLACEMENT INTERFACES.</p>\n"
"            </div>\n"
"            \n"
"            <div class=\"team-card\">\n"
"                <div class=\"team-meta\">MODULE 03 — MATRIX COMPUTATION</div>\n"
"                <h3>MITHRAN</h3>\n"
"                <p>MANAGING STEP ARRAY PROPULSION DELAYS, PRESET PACKET STREAM INJECTIONS, AND THE REAL-TIME 16-CHANNEL MATRIX SIGNAL ENGINES.</p>\n"
"            </div>\n"
"            \n"
"            <div class=\"team-card\" id=\"simulation-card-view\">\n"
"                <div class=\"team-meta\">MODULE 04 — REALTIME EMULATION</div>\n"
"                <h3>3D STENCIL ARRAYS</h3>\n"
"                <p>VISUAL CORE RUNNING LOCAL STEP MONITOR ENGINE FOR ACTIVE STATE TRACING AND POSITION MONITORING.</p>\n"
"                <div class=\"sim-container\">\n"
"                    <div class=\"sim-label\">Isometric 4x4 Actuator Pin Simulator</div>\n"
"                    <canvas id=\"stencil3DCanvas\" width=\"300\" height=\"200\"></canvas>\n"
"                </div>\n"
"            </div>\n"
"            \n"
"            <!-- ACKNOWLEDGEMENT FOOTER MATRIX -->\n"
"            <div class=\"tribute-card\">\n"
"                <div class=\"tribute-meta\">// SYSTEM ACKNOWLEDGEMENT & HONORARY CLOSURE</div>\n"
"                <p>OUR DEEPEST GRATITUDE AND HIGHEST PRAISE TO OUR MENTOR, SANJITH SIR, AND THE ENTIRE SCHOOL DEPARTMENT. YOUR INVALUABLE GUIDANCE, UNWAVERING SUPPORT, AND VISIONARY LEADERSHIP PAVED THE PATHWAY FOR THE VOLT VORTEX FRAMEWORK REALIZATION.</p>\n"
"            </div>\n"
"        </section>\n"
"        \n"
"        <section class=\"control-panel\">\n"
"            <div class=\"status-header\">\n"
"                <div>\n"
"                    <h3 style=\"font-size:16px; font-weight:bold;\">VORTEX MAIN ENGINE</h3>\n"
"                    <p style=\"font-size:11px; color:var(--text-muted); text-transform:uppercase;\">16-Ch Dynamic Matrix Array Injector</p>\n"
"                </div>\n"
"                <div class=\"status-bar\">\n"
"                    <div id=\"master-status\" class=\"badge disconnected\">MASTER</div>\n"
"                    <div id=\"slave-status\" class=\"badge disconnected\">NODE</div>\n"
"                </div>\n"
"            </div>\n"
"            \n"
"            <div class=\"panel-block\">\n"
"                <h4>GEOMETRY FRAME PATTERN GENERATOR</h4>\n"
"                <div class=\"grid-4x4\" id=\"pixelGrid\"></div>\n"
"                <div class=\"preset-group\">\n"
"                    <button class=\"btn-preset\" onmouseenter=\"playSynth('hover')\" onclick=\"applyShape('x')\">INJECT SHAPE: X</button>\n"
"                    <button class=\"btn-preset\" onmouseenter=\"playSynth('hover')\" onclick=\"applyShape('square')\">INJECT SHAPE: BOX</button>\n"
"                </div>\n"
"                <button class=\"btn-action\" onmouseenter=\"playSynth('hover')\" onclick=\"firePattern()\">FIRE SEQUENCE MATRIX TIMELINE</button>\n"
"                <button class=\"btn-action btn-clear\" onmouseenter=\"playSynth('hover')\" onclick=\"clearGrid()\">RESET LAYOUT CORES</button>\n"
"            </div>\n"
"            \n"
"            <div class=\"engine-grid\">\n"
"                <div class=\"panel-block\">\n"
"                    <h4>MASTER BUS ENGINE (1-8)</h4>\n"
"                    <div id=\"master-relays\"></div>\n"
"                </div>\n"
"                <div class=\"panel-block\">\n"
"                    <h4>NODE EXT MATRIX (9-16)</h4>\n"
"                    <div id=\"slave-relays\"></div>\n"
"                </div>\n"
"            </div>\n"
"        </section>\n"
"    </main>\n"
"    \n"
"    <script src=\"/script.js\"></script>\n"
"</body>\n"
"</html>";

void setup() {
  Serial.begin(115200);
  for (int i = 0; i < 8; i++) {
    pinMode(relayPins[i], OUTPUT);
    digitalWrite(relayPins[i], LOW);
  }

  Serial.println("\nInitializing Home Wi-Fi Channel...");
  WiFi.mode(WIFI_STA); 
  WiFi.disconnect(true); 
  delay(1000); 

  WiFi.begin(ssid, password);
  
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 20) {
    delay(500);
    Serial.print(".");
    attempts++;
  }

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("\n[ERROR] Connection Timeout!");
    delay(3000);
    ESP.restart(); 
  }
  
  int32_t activeChannel = WiFi.channel();
  Serial.printf("\nConnected Successfully! Network IP: %s\n", WiFi.localIP().toString().c_str());

  if (esp_now_init() != ESP_OK) return;
  esp_now_register_recv_cb(OnDataRecv);

  memcpy(peerInfo.peer_addr, slaveMacAddress, 6);
  peerInfo.channel = activeChannel;  
  peerInfo.encrypt = false;
  esp_now_add_peer(&peerInfo);

  ws.onEvent(onEvent);
  server.addHandler(&ws);
  
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request){
    request->send_P(200, "text/html", index_html);
  });
  
  server.on("/script.js", HTTP_GET, [](AsyncWebServerRequest *request){
    request->send_P(200, "application/javascript", script_js);
  });
  
  server.begin();
  Serial.println("System Infrastructure Engine Active.");
}

void loop() {
  ws.cleanupClients();

  if (slaveConnected && (millis() - lastSlavePing > 5000)) {
    slaveConnected = false;
  }

  if (millis() - lastStatusUpdate > 1500) {
    lastStatusUpdate = millis();
    StaticJsonDocument<100> statusDoc;
    statusDoc["type"] = "status";
    statusDoc["slaveConnected"] = slaveConnected;
    
    String jsonString;
    serializeJson(statusDoc, jsonString);
    ws.textAll(jsonString);
  }
}