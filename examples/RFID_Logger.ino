/*
  RFID Logger — ESP32 + PN532 (I2C)
  AP Mode | Static IP: 192.168.4.1
  Web UI: view / delete / export CSV

  Wiring:
    PN532 SDA  → GPIO 21
    PN532 SCL  → GPIO 22
    PN532 VCC  → 3.3V
    PN532 GND  → GND
    PN532 DIP  → SW1=ON, SW2=OFF  (I2C mode)
*/

#include <WiFi.h>
#include <WebServer.h>
#include <Wire.h>
#include <Adafruit_PN532.h>
#include <time.h>

// ─── AP Config ───────────────────────────────────────────────
const char* AP_SSID     = "RFID_Logger";
const char* AP_PASSWORD = "rfid1234";          // min 8 chars; set "" for open
IPAddress   AP_IP(192, 168, 4, 1);
IPAddress   AP_GATEWAY(192, 168, 4, 1);
IPAddress   AP_SUBNET(255, 255, 255, 0);

// ─── PN532 I2C ───────────────────────────────────────────────
#define SDA_PIN 21
#define SCL_PIN 22
Adafruit_PN532 nfc(SDA_PIN, SCL_PIN);

// ─── Web Server ───────────────────────────────────────────────
WebServer server(80);

// ─── Data Store ───────────────────────────────────────────────
struct CardEntry {
  String uid;
  String cardType;
  String firstSeen;
  String lastSeen;
  uint32_t scanCount;
};

#define MAX_CARDS 100
CardEntry cards[MAX_CARDS];
int cardCount = 0;
uint32_t totalScans = 0;

// ─── Time ─────────────────────────────────────────────────────
unsigned long bootMillis = 0;

String getTimestamp() {
  unsigned long ms = millis() - bootMillis;
  uint32_t secs = ms / 1000;
  uint32_t mins = secs / 60;
  uint32_t hrs  = mins / 60;
  uint32_t days = hrs  / 24;
  char buf[32];
  snprintf(buf, sizeof(buf), "Day%u %02u:%02u:%02u",
           days, hrs % 24, mins % 60, secs % 60);
  return String(buf);
}

// ─── UID helper ───────────────────────────────────────────────
String uidToString(uint8_t* uid, uint8_t len) {
  String s = "";
  for (uint8_t i = 0; i < len; i++) {
    if (i) s += ":";
    if (uid[i] < 0x10) s += "0";
    s += String(uid[i], HEX);
  }
  s.toUpperCase();
  return s;
}

// ─── Card type detection ──────────────────────────────────────
// Detection logic:
//   UID length 4 bytes → MIFARE Classic 1K/4K or MIFARE Mini (distinguished by SAK)
//   UID length 7 bytes → MIFARE Ultralight / NTAG (ISO14443-3A, SAK=0x00)
//                      or MIFARE Classic with 7-byte UID (SAK=0x08/0x18)
//   UID length 10 bytes → ISO14443-3B / rare tags
//
// SAK (Select Acknowledge) byte from PN532 readPassiveTargetID:
//   0x00 → ISO14443-3A (Ultralight, NTAG2xx)
//   0x08 → MIFARE Classic 1K
//   0x09 → MIFARE Mini
//   0x18 → MIFARE Classic 4K
//   0x20 → ISO14443-4 (MIFARE Plus, DESFire)
//   0x28 → ISO14443-4 + ISO18092

String detectCardType(uint8_t uidLen, uint8_t sak) {
  switch (sak) {
    case 0x00:
      if (uidLen == 7) return "NTAG / Ultralight";
      return "ISO14443-3A";
    case 0x08: return "MIFARE Classic 1K";
    case 0x09: return "MIFARE Mini";
    case 0x18: return "MIFARE Classic 4K";
    case 0x20: return "MIFARE Plus / DESFire";
    case 0x28: return "ISO14443-4 + NFC";
    case 0x10:
    case 0x11: return "MIFARE Plus";
    default:
      return "Unknown (SAK=0x" + String(sak, HEX) + ")";
  }
}

// ─── Card logging ─────────────────────────────────────────────
void logCard(String uid, String cardType) {
  totalScans++;
  // Check existing
  for (int i = 0; i < cardCount; i++) {
    if (cards[i].uid == uid) {
      cards[i].lastSeen = getTimestamp();
      cards[i].scanCount++;
      return;
    }
  }
  // New card
  if (cardCount < MAX_CARDS) {
    cards[cardCount].uid       = uid;
    cards[cardCount].cardType  = cardType;
    cards[cardCount].firstSeen = getTimestamp();
    cards[cardCount].lastSeen  = getTimestamp();
    cards[cardCount].scanCount = 1;
    cardCount++;
  }
}

// ─── HTML Page ────────────────────────────────────────────────
const char HTML_HEAD[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html><head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>RFID Logger</title>
<style>
*{box-sizing:border-box;margin:0;padding:0}
body{font-family:monospace;background:#0a0f1a;color:#e2e8f0;min-height:100vh}
.header{background:#0f172a;border-bottom:1px solid #1e293b;padding:14px 20px;display:flex;align-items:center;justify-content:space-between}
.header h1{font-size:15px;letter-spacing:3px;color:#38bdf8}
.badge{background:#1e293b;color:#94a3b8;font-size:11px;padding:3px 10px;border-radius:4px;border:0.5px solid #334155}
.stats{display:flex;gap:0;border-bottom:1px solid #1e293b}
.stat{flex:1;padding:10px 20px;border-right:0.5px solid #1e293b;font-size:11px;color:#64748b;letter-spacing:1px}
.stat span{display:block;color:#38bdf8;font-size:18px;font-weight:700;margin-top:2px}
.toolbar{padding:10px 20px;display:flex;gap:8px;border-bottom:1px solid #1e293b;background:#0f172a}
.btn{font-family:monospace;font-size:11px;padding:6px 14px;border-radius:4px;cursor:pointer;letter-spacing:1px;text-decoration:none;display:inline-block}
.btn-export{background:#042c53;color:#7dd3fc;border:0.5px solid #185fa5}
.btn-clear{background:#1c0505;color:#fca5a5;border:0.5px solid #7f1d1d}
.btn-del{background:none;border:none;color:#f87171;cursor:pointer;font-size:16px;font-family:monospace;opacity:0.6;padding:0 6px}
.btn-del:hover{opacity:1}
.table-wrap{overflow-x:auto;padding:0}
table{width:100%;border-collapse:collapse;font-size:12px;min-width:550px}
thead tr{background:#0f172a}
th{color:#475569;font-weight:400;letter-spacing:2px;padding:9px 14px;text-align:left;font-size:10px;border-bottom:0.5px solid #1e293b}
tbody tr{border-bottom:0.5px solid #1e293b}
tbody tr:hover{background:#0f172a}
td{padding:9px 14px}
.uid{color:#38bdf8;font-weight:700;letter-spacing:1px}
.cnt{color:#a78bfa;text-align:center}
.ts{color:#64748b;font-size:11px}
.num{color:#475569}
.type-badge{font-size:10px;padding:2px 7px;border-radius:3px;letter-spacing:0.5px;white-space:nowrap}
.type-classic{background:#1a1a0a;color:#fbbf24;border:0.5px solid #92400e}
.type-ntag{background:#0a1a10;color:#4ade80;border:0.5px solid #166534}
.type-plus{background:#0a0f1a;color:#818cf8;border:0.5px solid #3730a3}
.type-unknown{background:#1a0f0a;color:#94a3b8;border:0.5px solid #475569}
.empty{text-align:center;padding:40px;color:#334155;font-size:13px;letter-spacing:2px}
.ping{display:inline-block;width:7px;height:7px;border-radius:50%;background:#22c55e;margin-right:6px;animation:blink 1.4s infinite}
@keyframes blink{0%,100%{opacity:1}50%{opacity:0.3}}
</style>
<script>
function delCard(uid){
  if(!confirm('Delete '+uid+'?'))return;
  fetch('/delete?uid='+encodeURIComponent(uid),{method:'POST'})
    .then(()=>location.reload());
}
function clearAll(){
  if(!confirm('Clear all logged cards?'))return;
  fetch('/clear',{method:'POST'}).then(()=>location.reload());
}
setTimeout(()=>location.reload(),10000);
</script>
</head><body>
<div class="header">
  <h1><span class="ping"></span>RFID LOGGER</h1>
  <div class="badge">192.168.4.1</div>
</div>
)rawliteral";

void handleRoot() {
  String html = FPSTR(HTML_HEAD);

  // Stats
  html += "<div class='stats'>";
  html += "<div class='stat'>CARDS<span>" + String(cardCount) + "</span></div>";
  html += "<div class='stat'>TOTAL SCANS<span>" + String(totalScans) + "</span></div>";
  html += "<div class='stat'>UPTIME<span style='font-size:13px'>" + getTimestamp() + "</span></div>";
  html += "</div>";

  // Toolbar
  html += "<div class='toolbar'>";
  html += "<a href='/export' class='btn btn-export'>&#8659; EXPORT CSV</a>";
  html += "<button onclick='clearAll()' class='btn btn-clear'>&#9249; CLEAR ALL</button>";
  html += "</div>";

  // Table
  html += "<div class='table-wrap'><table>";
  html += "<thead><tr><th>#</th><th>UID</th><th>TYPE</th><th>FIRST SEEN</th><th>LAST SEEN</th><th>SCANS</th><th></th></tr></thead>";
  html += "<tbody>";

  if (cardCount == 0) {
    html += "<tr><td colspan='7' class='empty'>NO CARDS SCANNED YET</td></tr>";
  } else {
    for (int i = 0; i < cardCount; i++) {
      // Pick badge class by card type
      String badgeClass = "type-unknown";
      String t = cards[i].cardType;
      if (t.indexOf("Classic") >= 0 || t.indexOf("Mini") >= 0) badgeClass = "type-classic";
      else if (t.indexOf("NTAG") >= 0 || t.indexOf("Ultralight") >= 0) badgeClass = "type-ntag";
      else if (t.indexOf("Plus") >= 0 || t.indexOf("DESFire") >= 0 || t.indexOf("NFC") >= 0) badgeClass = "type-plus";

      html += "<tr>";
      html += "<td class='num'>" + String(i + 1) + "</td>";
      html += "<td class='uid'>" + cards[i].uid + "</td>";
      html += "<td><span class='type-badge " + badgeClass + "'>" + cards[i].cardType + "</span></td>";
      html += "<td class='ts'>" + cards[i].firstSeen + "</td>";
      html += "<td class='ts'>" + cards[i].lastSeen + "</td>";
      html += "<td class='cnt'>" + String(cards[i].scanCount) + "</td>";
      html += "<td><button class='btn-del' onclick=\"delCard('" + cards[i].uid + "')\">&#215;</button></td>";
      html += "</tr>";
    }
  }

  html += "</tbody></table></div>";
  html += "</body></html>";

  server.send(200, "text/html", html);
}

void handleExport() {
  String csv = "index,uid,card_type,first_seen,last_seen,scan_count\r\n";
  for (int i = 0; i < cardCount; i++) {
    csv += String(i + 1) + ",";
    csv += cards[i].uid + ",";
    csv += cards[i].cardType + ",";
    csv += cards[i].firstSeen + ",";
    csv += cards[i].lastSeen + ",";
    csv += String(cards[i].scanCount) + "\r\n";
  }
  server.sendHeader("Content-Disposition", "attachment; filename=rfid_log.csv");
  server.send(200, "text/csv", csv);
}

void handleDelete() {
  if (!server.hasArg("uid")) { server.send(400, "text/plain", "Missing UID"); return; }
  String target = server.arg("uid");
  for (int i = 0; i < cardCount; i++) {
    if (cards[i].uid == target) {
      totalScans -= cards[i].scanCount;
      for (int j = i; j < cardCount - 1; j++) cards[j] = cards[j + 1];
      cardCount--;
      server.send(200, "text/plain", "OK");
      return;
    }
  }
  server.send(404, "text/plain", "Not found");
}

void handleClear() {
  cardCount = 0;
  totalScans = 0;
  server.send(200, "text/plain", "OK");
}

// ─── Setup ────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  bootMillis = millis();

  // PN532
  Wire.begin(SDA_PIN, SCL_PIN);
  nfc.begin();
  uint32_t versiondata = nfc.getFirmwareVersion();
  if (!versiondata) {
    Serial.println("PN532 not found! Check wiring.");
    while (1) delay(1000);
  }
  Serial.print("PN532 firmware: ");
  Serial.println((versiondata >> 16) & 0xFF);
  nfc.SAMConfig();

  // WiFi AP
  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(AP_IP, AP_GATEWAY, AP_SUBNET);
  if (strlen(AP_PASSWORD) >= 8)
    WiFi.softAP(AP_SSID, AP_PASSWORD);
  else
    WiFi.softAP(AP_SSID);

  Serial.print("AP IP: ");
  Serial.println(WiFi.softAPIP());

  // Routes
  server.on("/",       handleRoot);
  server.on("/export", handleExport);
  server.on("/delete", HTTP_POST, handleDelete);
  server.on("/clear",  HTTP_POST, handleClear);
  server.begin();

  Serial.println("HTTP server started");
}

// ─── Loop ─────────────────────────────────────────────────────
void loop() {
  server.handleClient();

  uint8_t uid[7];
  uint8_t uidLen;

  // Use readPassiveTargetID for detection; then extract SAK via InListPassiveTarget raw command
  // This avoids re-scanning: readPassiveTargetID internally issues InListPassiveTarget,
  // but Adafruit lib discards SAK. We issue our own command only when a card is present.

  // Poll for card presence first (non-blocking, 100ms timeout)
  if (nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, &uidLen, 100)) {

    // Re-issue InListPassiveTarget to capture SAK
    // PN532 Application Note UM10232 §7.3.5
    uint8_t sak = 0x00;
    uint8_t pn532_packetbuffer[64];

    pn532_packetbuffer[0] = PN532_COMMAND_INLISTPASSIVETARGET;
    pn532_packetbuffer[1] = 1;     // max 1 target
    pn532_packetbuffer[2] = 0x00;  // 106 kbps ISO14443A

    if (nfc.sendCommandCheckAck(pn532_packetbuffer, 3)) {
      uint8_t len = nfc.readResponse(pn532_packetbuffer, sizeof(pn532_packetbuffer));
      // Response layout (after 0xD5 0x4B prefix stripped by lib):
      // [0]=numTargets [1]=Tg [2]=ATQA_LSB [3]=ATQA_MSB [4]=SAK [5]=NFCIDLength [6..]=NFCID
      if (len >= 6 && pn532_packetbuffer[0] >= 1) {
        sak = pn532_packetbuffer[4];
      }
    }

    String uidStr = uidToString(uid, uidLen);
    String ctype  = detectCardType(uidLen, sak);
    logCard(uidStr, ctype);
    Serial.println("Scanned: " + uidStr + "  type=" + ctype + "  SAK=0x" + String(sak, HEX));
    delay(500);  // debounce
  }
}
