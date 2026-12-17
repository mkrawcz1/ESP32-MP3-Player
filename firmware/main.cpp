#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <Update.h>
#include <esp_system.h>

constexpr char VERSION[] = "0.1.1";
constexpr uint8_t LED1_PIN = 18;
constexpr uint8_t LED2_PIN = 19;
constexpr char USER[] = "admin";
WebServer server(80);
Preferences prefs;
String secret, apName;
bool updating = false, updateOK = false, restartPending = false;
uint32_t restartAt = 0;

bool authorized() {
  return server.authenticate(USER, secret.c_str());
}
bool requireAuth() {
  if (authorized()) return true;
  server.requestAuthentication();
  return false;
}
void scheduleRestart() { restartPending = true; restartAt = millis() + 1500; }
String esc(const String &s) {
  String out;
  for (size_t i=0; i<s.length(); ++i) {
    switch(s[i]) {
      case '&': out += "&amp;"; break;
      case '<': out += "&lt;"; break;
      case '>': out += "&gt;"; break;
      case '"': out += "&quot;"; break;
      case '\'': out += "&#39;"; break;
      default: out += s[i];
    }
  }
  return out;
}
void root() {
  if (!requireAuth()) return;
  String html = F("<!doctype html><html lang='pl'><meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1'><title>ESP32 MP3 Player</title><style>body{font:16px system-ui;max-width:640px;margin:2em auto;padding:0 1em}input,button{padding:.6em;margin:.4em 0;max-width:100%}section{border-top:1px solid #ccc;padding:1em 0}</style><h1>ESP32 MP3 Player</h1><p>Firmware: ");
  html += VERSION;
  html += F("<br>Uptime [s]: "); html += String(millis()/1000);
  html += F("<br>Free heap [B]: "); html += String(ESP.getFreeHeap());
  html += F("<br>AP: "); html += esc(apName); html += F(" / "); html += WiFi.softAPIP().toString();
  html += F("<br>STA: ");
  if (WiFi.status()==WL_CONNECTED) { html += esc(WiFi.SSID()); html += F(" / "); html += WiFi.localIP().toString(); }
  else html += F("rozłączona");
  html += F("</p><section><h2>Wi-Fi</h2><form method='post' action='/wifi'><label>SSID<br><input name='ssid' maxlength='32' required></label><br><label>Hasło<br><input name='password' type='password' maxlength='63'></label><br><button>Zapisz i restartuj</button></form></section><section><h2>OTA firmware</h2><form method='post' action='/update' enctype='multipart/form-data'><input type='file' name='firmware' accept='.bin' required><br><button>Wgraj firmware</button></form><p>Wybierz firmware.bin, nie obraz całej pamięci.</p></section><section><form method='post' action='/restart'><button>Restart</button></form></section></html>");
  server.sendHeader("Cache-Control", "no-store");
  server.send(200,"text/html; charset=utf-8",html);
}
void wifiSave() {
  if (!requireAuth()) return;
  if (updating || restartPending) { server.send(409,"text/plain","Busy"); return; }
  String ssid=server.arg("ssid"), pass=server.arg("password");
  if (!ssid.length() || ssid.length()>32 || pass.length()>63 || (pass.length() && pass.length()<8)) { server.send(400,"text/plain","Invalid credentials"); return; }
  prefs.putString("ssid",ssid); prefs.putString("pass",pass);
  server.send(200,"text/plain","Saved. Restarting."); scheduleRestart();
}
void upload() {
  if (!authorized() || restartPending) return;
  HTTPUpload &u=server.upload();
  switch(u.status) {
    case UPLOAD_FILE_START:
      updateOK=false; updating=Update.begin(UPDATE_SIZE_UNKNOWN,U_FLASH); break;
    case UPLOAD_FILE_WRITE:
      if (updating && Update.write(u.buf,u.currentSize)!=u.currentSize) { Update.abort(); updating=false; }
      break;
    case UPLOAD_FILE_END:
      if (updating) updateOK=Update.end(true);
      updating=false; break;
    case UPLOAD_FILE_ABORTED:
      if (updating) Update.abort(); updating=false; updateOK=false; break;
    default: break;
  }
}
void setup() {
  Serial.begin(115200);
  // Reserved active-high LED outputs; keep off until behavior is defined.
  pinMode(LED1_PIN, OUTPUT); digitalWrite(LED1_PIN, LOW);
  pinMode(LED2_PIN, OUTPUT); digitalWrite(LED2_PIN, LOW);
  // Hold amplifier shutdown low; external hardware pull-down recommended.
  pinMode(33,OUTPUT); digitalWrite(33,LOW);
  prefs.begin("mp3player",false);
  secret=prefs.getString("admin","");
  if (secret.length()<12) {
    char buf[25]; snprintf(buf,sizeof(buf),"%08lx%08lx%08lx",(unsigned long)esp_random(),(unsigned long)esp_random(),(unsigned long)esp_random());
    secret=buf; prefs.putString("admin",secret);
  }
  char suffix[7]; snprintf(suffix,sizeof(suffix),"%06lX",(unsigned long)(ESP.getEfuseMac() & 0xFFFFFF));
  apName=String("MP3-Player-")+suffix;
  WiFi.mode(WIFI_AP_STA);
  WiFi.setAutoReconnect(true);
  WiFi.softAP(apName.c_str(),secret.c_str());
  String ssid=prefs.getString("ssid","");
  if (ssid.length()) WiFi.begin(ssid.c_str(),prefs.getString("pass","").c_str());
  Serial.printf("\nMP3 Player %s\nAP: %s\nAP and admin password: %s\nPortal: http://192.168.4.1/\n",VERSION,apName.c_str(),secret.c_str());
  server.on("/",HTTP_GET,root);
  server.on("/wifi",HTTP_POST,wifiSave);
  server.on("/restart",HTTP_POST,[]{if(!requireAuth())return; if(updating||restartPending){server.send(409,"text/plain","Busy");return;} server.send(200,"text/plain","Restarting");scheduleRestart();});
  server.on("/update",HTTP_POST,[]{if(!requireAuth())return; bool ok=updateOK; updateOK=false; server.send(ok?200:500,"text/plain",ok?"OTA OK. Restarting.":"OTA failed"); if(ok)scheduleRestart();},upload);
  server.onNotFound([]{server.send(404,"text/plain","Not found");});
  server.begin();
}
void loop() {
  server.handleClient();
  if(restartPending && (int32_t)(millis()-restartAt)>=0) ESP.restart();
  delay(2);
}
