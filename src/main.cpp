// PLANE RADAR - live overhead aircraft on a 3.2" ESP32 touchscreen.
// Data: adsb.lol (aircraft near a point, open data) + adsbdb.com (callsign -> route).
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiManager.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <HTTPUpdate.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <time.h>
#include "aircraft.h"
#include "shapes.h"

#define BOOT_BTN 0

// ---------- over-the-air updates ----------
// The board checks this file once a day; if "version" is higher than FW_VERSION it installs "url".
#define FW_VERSION 2
#define FW_LABEL "v2"
static const char* UPDATE_CHECK_URL = "https://kskarp7.github.io/plane-radar/version.json";

// ---------- colours: radar greens ----------
static const uint16_t G1 = 0x07E0;  // brightest
static const uint16_t G2 = 0x05E0;
static const uint16_t G3 = 0x03E0;
static const uint16_t G4 = 0x0280;
static const uint16_t G5 = 0x0100;  // faintest
static const uint16_t AMBER = 0xFD20;
static const uint16_t RED = 0xF800;

// ---------- layout ----------
static const int BAR_H = 28;     // status bar
static const int RAD = 240;      // radar sprite is RAD x RAD
static const int PANEL_Y = BAR_H + RAD;
static const int PANEL_H = 320 - PANEL_Y;
static const int RANGES[] = {5, 10, 25, 50};
static const int NRANGES = 4;

TFT_eSPI tft;
TFT_eSprite radar(&tft);
TFT_eSprite panel(&tft);
Preferences prefs;

// ---------- settings ----------
struct Cal { bool ok; bool swap; int ax0, ax1, b0, b2; } cal;
float homeLat = NAN, homeLon = NAN;
bool manualLoc = false;
char cityName[32] = "";
long tzOffset = 0;
volatile int rangeIdx = 2;
volatile bool forceFetch = false;

// ---------- aircraft data ----------
struct Plane {
  char hex[7], flight[9], reg[11], type[5], desc[32], cat[3], squawk[5];
  int32_t alt; int16_t gs, track, rate; float dist, brg, n, e; bool emerg;
};
#define MAXP 80
Plane planes[MAXP]; int nPlanes = 0; volatile uint32_t planesVersion = 0;
volatile uint32_t lastFetchOk = 0; volatile int lastHttp = 0;
volatile uint32_t dataAt = 0;          // millis() when the current plane list was fetched
char netStatus[16] = "STARTING";       // shown bottom-right of the radar
volatile bool updating = false;
static Plane tmpPlanes[MAXP];
Plane ui[MAXP]; int nUi = 0; uint32_t uiVersion = 0;   // UI-side copy
SemaphoreHandle_t dataMx;

struct Route { char cs[9]; uint8_t state; char org[5], dst[5], orgCity[24], dstCity[24], airline[28]; };
#define NROUTE 24
Route routes[NROUTE]; int routeNext = 0; char routeWant[9] = "";
enum { RT_EMPTY = 0, RT_PENDING, RT_OK, RT_UNKNOWN };

// ---------- UI state ----------
enum Screen { SCR_RADAR, SCR_CARD };
Screen screen = SCR_RADAR;
char selectedHex[7] = "";
int16_t blipX[MAXP], blipY[MAXP];
uint32_t cardDrawnVersion = 0, cardLostAt = 0;
char panelSig[96] = "";

// =====================================================================
// helpers
// =====================================================================
static void trimCopy(char* dst, const char* src, size_t n) {
  strlcpy(dst, src ? src : "", n);
  for (int i = strlen(dst) - 1; i >= 0 && dst[i] == ' '; i--) dst[i] = 0;
}
static const char* compass8(float brg) {
  static const char* d[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  return d[(int)((brg + 22.5f) / 45.0f) & 7];
}
static void fmtThousands(char* out, size_t n, long v) {
  if (v >= 1000) snprintf(out, n, "%ld,%03ld", v / 1000, v % 1000);
  else snprintf(out, n, "%ld", v);
}
static bool airlineCallsign(const char* cs) {
  return strlen(cs) >= 4 && isalpha(cs[0]) && isalpha(cs[1]) && isalpha(cs[2]) && isdigit(cs[3]);
}
static const char* planeName(const Plane& p) {
  const TypeInfo* t = lookupType(p.type);
  if (t) return t->name;
  if (p.desc[0]) return p.desc;
  if (p.type[0]) return p.type;
  return "Unknown aircraft";
}
static Shape planeShape(const Plane& p) {
  const TypeInfo* t = lookupType(p.type);
  return t ? t->shape : shapeForCategory(p.cat);
}
static bool getRoute(const char* cs, Route& out) {
  bool found = false;
  xSemaphoreTake(dataMx, portMAX_DELAY);
  for (auto& r : routes) if (r.state != RT_EMPTY && strcmp(r.cs, cs) == 0) { out = r; found = true; break; }
  xSemaphoreGive(dataMx);
  return found;
}

// =====================================================================
// networking (runs in its own task so the radar animation never stutters)
// =====================================================================
// Sources: 0 = adsb.fi (main: ~1 request/sec allowed, no daily cap)
//          1 = adsb.lol (backup only: capped at 500 requests/day, so used sparingly)
// Returns the HTTP code (200 = ok; <0 = network error).
static int fetchPlanes(int src) {
  WiFiClientSecure client; client.setInsecure();
  HTTPClient http; http.setTimeout(10000);
  int rnm = RANGES[rangeIdx];
  char url[128];
  const char* key;
  if (src == 0) {
    snprintf(url, sizeof url, "https://opendata.adsb.fi/api/v2/lat/%.4f/lon/%.4f/dist/%d", homeLat, homeLon, rnm);
    http.useHTTP10(true);  // adsb.fi: plain (non-chunked) reply
    key = "aircraft";
  } else {
    snprintf(url, sizeof url, "https://api.adsb.lol/v2/point/%.4f/%.4f/%d", homeLat, homeLon, rnm);
    key = "ac";            // adsb.lol requires HTTP/1.1
  }
  if (!http.begin(client, url)) return -100;
  http.setUserAgent("PlaneRadar/1.1 (ESP32 desk display)");
  int code = http.GET(); lastHttp = code;
  if (code != 200) { Serial.printf("planes src%d HTTP %d\n", src, code); http.end(); return code; }

  JsonDocument filter;
  JsonObject f = filter[key].add<JsonObject>();
  for (const char* k : {"hex", "flight", "r", "t", "desc", "category", "squawk", "emergency", "alt_baro",
                        "alt_geom", "gs", "track", "baro_rate", "geom_rate", "lat", "lon"}) f[k] = true;
  JsonDocument doc;
  DeserializationError err;
  if (http.getSize() > 0) err = deserializeJson(doc, http.getStream(), DeserializationOption::Filter(filter));
  else { String body = http.getString(); err = deserializeJson(doc, body, DeserializationOption::Filter(filter)); }  // chunked reply
  http.end();
  if (err && err != DeserializationError::NoMemory) { Serial.printf("json: %s\n", err.c_str()); return -200; }

  float cosLat = cosf(homeLat * DEG_TO_RAD);
  int n = 0;
  for (JsonObject a : doc[key].as<JsonArray>()) {
    if (n >= MAXP) break;
    if (a["lat"].isNull() || a["lon"].isNull()) continue;
    JsonVariant alt = a["alt_baro"];
    if (alt.is<const char*>()) continue;  // "ground": skip planes sitting on the ramp
    Plane& p = tmpPlanes[n];
    memset(&p, 0, sizeof p);
    strlcpy(p.hex, a["hex"] | "", sizeof p.hex);
    trimCopy(p.flight, a["flight"] | "", sizeof p.flight);
    strlcpy(p.reg, a["r"] | "", sizeof p.reg);
    strlcpy(p.type, a["t"] | "", sizeof p.type);
    strlcpy(p.desc, a["desc"] | "", sizeof p.desc);
    strlcpy(p.cat, a["category"] | "", sizeof p.cat);
    strlcpy(p.squawk, a["squawk"] | "", sizeof p.squawk);
    p.alt = alt.isNull() ? (long)(a["alt_geom"] | 0) : alt.as<long>();
    p.gs = lroundf(a["gs"] | 0.0f);
    p.track = lroundf(a["track"] | 0.0f);
    p.rate = a["baro_rate"].isNull() ? (int)(a["geom_rate"] | 0) : (int)(a["baro_rate"] | 0);
    const char* em = a["emergency"] | "none";
    p.emerg = strcmp(em, "none") != 0 || !strcmp(p.squawk, "7500") || !strcmp(p.squawk, "7600") ||
              !strcmp(p.squawk, "7700");
    float dN = ((float)a["lat"] - homeLat) * 60.0f, dE = ((float)a["lon"] - homeLon) * 60.0f * cosLat;
    p.n = dN; p.e = dE;
    p.dist = sqrtf(dN * dN + dE * dE);
    p.brg = fmodf(atan2f(dE, dN) * RAD_TO_DEG + 360.0f, 360.0f);
    if (p.dist > rnm * 1.05f) continue;
    n++;
  }
  for (int i = 1; i < n; i++) {  // sort nearest first
    Plane t = tmpPlanes[i]; int j = i - 1;
    while (j >= 0 && tmpPlanes[j].dist > t.dist) { tmpPlanes[j + 1] = tmpPlanes[j]; j--; }
    tmpPlanes[j + 1] = t;
  }
  xSemaphoreTake(dataMx, portMAX_DELAY);
  memcpy(planes, tmpPlanes, n * sizeof(Plane)); nPlanes = n; planesVersion++; lastFetchOk = dataAt = millis();
  xSemaphoreGive(dataMx);
  Serial.printf("planes src%d: %d within %d nm, heap %u\n", src, n, rnm, ESP.getFreeHeap());
  return 200;
}

static void fetchRoute(const char* cs) {
  Route r{}; strlcpy(r.cs, cs, sizeof r.cs); r.state = RT_UNKNOWN;
  WiFiClientSecure client; client.setInsecure();
  HTTPClient http; http.setTimeout(8000);
  char url[96]; snprintf(url, sizeof url, "https://api.adsbdb.com/v0/callsign/%s", cs);
  if (http.begin(client, url)) {
    http.setUserAgent("PlaneRadar/1.0 (ESP32 desk display)");
    int code = http.GET();
    if (code == 200) {
      JsonDocument doc;
      if (!deserializeJson(doc, http.getString())) {
        JsonObject fr = doc["response"]["flightroute"];
        if (!fr.isNull()) {
          const char* o = fr["origin"]["iata_code"] | (const char*)(fr["origin"]["icao_code"] | "");
          const char* d = fr["destination"]["iata_code"] | (const char*)(fr["destination"]["icao_code"] | "");
          strlcpy(r.org, o, sizeof r.org); strlcpy(r.dst, d, sizeof r.dst);
          strlcpy(r.orgCity, fr["origin"]["municipality"] | "", sizeof r.orgCity);
          strlcpy(r.dstCity, fr["destination"]["municipality"] | "", sizeof r.dstCity);
          strlcpy(r.airline, fr["airline"]["name"] | "", sizeof r.airline);
          if (r.org[0] && r.dst[0]) r.state = RT_OK;
        }
      }
    } else if (code < 0) { http.end(); return; }  // network error: try again later
    http.end();
  }
  xSemaphoreTake(dataMx, portMAX_DELAY);
  routes[routeNext] = r; routeNext = (routeNext + 1) % NROUTE;
  xSemaphoreGive(dataMx);
  Serial.printf("route %s: %s>%s\n", cs, r.org, r.dst);
}

static void setStatus(const char* s) { strlcpy(netStatus, s, sizeof netStatus); }

// Ask GitHub Pages whether a newer firmware exists; if so, download and install it (board reboots).
static void checkForUpdate() {
  char url[160] = "";
  int latest = 0;
  {
    WiFiClientSecure client; client.setInsecure();
    HTTPClient http; http.setTimeout(10000);
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    if (!http.begin(client, UPDATE_CHECK_URL)) return;
    int code = http.GET();
    if (code == 200) {
      JsonDocument doc;
      if (!deserializeJson(doc, http.getString())) {
        latest = doc["version"] | 0;
        strlcpy(url, doc["url"] | "", sizeof url);
      }
    }
    http.end();
    Serial.printf("update check: have %d, latest %d (HTTP %d)\n", FW_VERSION, latest, code);
  }
  if (latest <= FW_VERSION || !url[0]) return;
  updating = true;
  vTaskDelay(pdMS_TO_TICKS(300));  // let the screen show "UPDATING"
  WiFiClientSecure client; client.setInsecure();
  httpUpdate.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  httpUpdate.rebootOnUpdate(true);
  HTTPUpdateResult r = httpUpdate.update(client, url);
  Serial.printf("update result %d: %s\n", r, httpUpdate.getLastErrorString().c_str());
  updating = false;  // only reached if it failed; try again at the next check
}

static void netTask(void*) {
  uint32_t lastPlanes = 0, waitMs = 0, lastBackup = 0;
  uint32_t nextUpdateCheck = 60000;  // first check 1 min after boot, then daily
  int fails = 0;
  for (;;) {
    if (WiFi.status() == WL_CONNECTED && millis() > nextUpdateCheck) {
      nextUpdateCheck = millis() + 24UL * 3600 * 1000;
      checkForUpdate();
    }
    if (WiFi.status() != WL_CONNECTED) setStatus("NO WIFI");
    else if (isnan(homeLat)) setStatus("NO LOCATION");
    else {
      if (forceFetch || lastPlanes == 0 || millis() - lastPlanes > waitMs) {
        forceFetch = false; lastPlanes = millis();
        int code = fetchPlanes(0);
        if (code == 200) { fails = 0; waitMs = 10000; setStatus("LIVE"); }
        else {
          fails++;
          // adsb.fi unhappy: back off (longer if it says "too many requests")
          waitMs = code == 429 ? 60000 : min(10000UL * fails, 60000UL);
          // after a few misses, try the backup, but at most once every 3 min (its 500/day cap)
          if (fails >= 3 && (lastBackup == 0 || millis() - lastBackup > 180000)) {
            lastBackup = millis();
            if (fetchPlanes(1) == 200) { setStatus("LIVE (BACKUP)"); continue; }
          }
          char b[16];
          if (code == 429) snprintf(b, sizeof b, "BUSY - WAIT");
          else if (code < 0) snprintf(b, sizeof b, "NET ERR %d", -code);
          else snprintf(b, sizeof b, "SERVER %d", code);
          setStatus(b);
        }
      }
      char want[9];
      xSemaphoreTake(dataMx, portMAX_DELAY); strlcpy(want, routeWant, sizeof want); xSemaphoreGive(dataMx);
      Route r;
      if (want[0] && !getRoute(want, r)) fetchRoute(want);
    }
    vTaskDelay(pdMS_TO_TICKS(200));
  }
}

static bool geolocate() {
  WiFiClient c; HTTPClient http; http.setTimeout(8000);
  if (!http.begin(c, "http://ip-api.com/json/?fields=status,lat,lon,city,offset")) return false;
  bool ok = false;
  if (http.GET() == 200) {
    JsonDocument doc;
    if (!deserializeJson(doc, http.getString()) && strcmp(doc["status"] | "", "success") == 0) {
      tzOffset = doc["offset"] | 0;
      if (!manualLoc) { homeLat = doc["lat"]; homeLon = doc["lon"]; strlcpy(cityName, doc["city"] | "", sizeof cityName); }
      ok = true;
    }
  }
  http.end();
  return ok;
}

// =====================================================================
// screens
// =====================================================================
static void msgScreen(const char* title, const char* l1 = "", const char* l2 = "", const char* l3 = "", const char* l4 = "") {
  tft.fillScreen(TFT_BLACK);
  tft.drawRect(4, 4, 232, 312, G4);
  drawShape(tft, 120, 80, 40, SH_NARROW, 0, G2, G3);
  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(G1, TFT_BLACK); tft.drawString(title, 120, 140, 4);
  tft.setTextColor(G2, TFT_BLACK);
  const char* ls[] = {l1, l2, l3, l4};
  for (int i = 0; i < 4; i++) tft.drawString(ls[i], 120, 184 + i * 22, 2);
}

static void drawStatusBar() {
  static uint32_t last = 0;
  if (millis() - last < 1000) return;
  last = millis();
  bool emerg = false; const Plane* ep = nullptr;
  for (int i = 0; i < nUi; i++) if (ui[i].emerg) { emerg = true; ep = &ui[i]; break; }
  if (emerg && (millis() / 1000) % 2 == 0) {
    tft.fillRect(0, 0, 240, BAR_H - 1, RED);
    char b[40]; snprintf(b, sizeof b, "EMERGENCY  %s  %s", ep->squawk, ep->flight[0] ? ep->flight : ep->hex);
    tft.setTextDatum(MC_DATUM); tft.setTextColor(TFT_WHITE, RED); tft.drawString(b, 120, BAR_H / 2, 2);
    return;
  }
  tft.fillRect(0, 0, 240, BAR_H - 1, TFT_BLACK);
  tft.drawFastHLine(0, BAR_H - 1, 240, G4);
  time_t now = time(nullptr);
  tft.setTextDatum(ML_DATUM);
  if (now > 1700000000) {
    struct tm lt, ut; localtime_r(&now, &lt); gmtime_r(&now, &ut);
    char b[24]; snprintf(b, sizeof b, "%02d:%02d", lt.tm_hour, lt.tm_min);
    tft.setTextColor(G1, TFT_BLACK); tft.drawString(b, 6, BAR_H / 2, 2);
    snprintf(b, sizeof b, "%02d%02dZ", ut.tm_hour, ut.tm_min);
    tft.setTextColor(G3, TFT_BLACK); tft.drawString(b, 50, BAR_H / 2, 2);
  }
  char r[16]; snprintf(r, sizeof r, "RNG %d NM", RANGES[rangeIdx]);
  tft.setTextDatum(MR_DATUM); tft.setTextColor(G1, TFT_BLACK); tft.drawString(r, 234, BAR_H / 2, 2);
}

static int focusIndex() {
  if (selectedHex[0]) for (int i = 0; i < nUi; i++) if (strcmp(ui[i].hex, selectedHex) == 0) return i;
  return nUi > 0 ? 0 : -1;
}

static void wantRouteFor(const Plane* p) {
  xSemaphoreTake(dataMx, portMAX_DELAY);
  strlcpy(routeWant, (p && airlineCallsign(p->flight)) ? p->flight : "", sizeof routeWant);
  xSemaphoreGive(dataMx);
}

static void routeLine(const Plane& p, char* out, size_t n) {
  if (!p.flight[0]) { snprintf(out, n, "%s", p.reg[0] ? p.reg : p.hex); return; }
  if (!airlineCallsign(p.flight)) { snprintf(out, n, "%s  private", p.flight); return; }
  Route r;
  if (!getRoute(p.flight, r)) snprintf(out, n, "%s  ...", p.flight);
  else if (r.state == RT_OK) snprintf(out, n, "%s  %s > %s", p.flight, r.org, r.dst);
  else snprintf(out, n, "%s", p.flight);
}

static void drawRadarFrame() {
  const int cx = RAD / 2, cy = RAD / 2, R = RAD / 2 - 6;
  const int rng = RANGES[rangeIdx];
  float sweep = fmodf(millis() * 0.09f, 360.0f);  // one turn every 4 s
  radar.fillSprite(TFT_BLACK);

  // sweep trail (fading wedges behind the beam)
  const uint16_t trail[] = {G3, G4, G4, G5, G5, G5, G5};
  for (int i = 6; i >= 0; i--) {
    float a1 = (sweep - (i + 1) * 6.0f) * DEG_TO_RAD, a2 = (sweep - i * 6.0f) * DEG_TO_RAD;
    radar.fillTriangle(cx, cy, cx + R * sinf(a1), cy - R * cosf(a1), cx + R * sinf(a2), cy - R * cosf(a2), trail[i]);
  }
  // range rings + grid
  for (int i = 1; i <= 3; i++) radar.drawCircle(cx, cy, R * i / 3, i == 3 ? G3 : G4);
  radar.drawFastHLine(cx - R, cy, 2 * R + 1, G5);
  radar.drawFastVLine(cx, cy - R, 2 * R + 1, G5);
  radar.setTextFont(1); radar.setTextDatum(MC_DATUM); radar.setTextColor(G3);
  radar.drawString("N", cx, cy - R - 0 + 4); radar.drawString("S", cx, cy + R - 3);
  radar.drawString("E", cx + R - 3, cy); radar.drawString("W", cx - R + 4, cy);
  radar.setTextDatum(BL_DATUM); radar.setTextColor(G4);
  for (int i = 1; i <= 2; i++) {  // outer ring = range, already shown in the status bar
    char b[6]; snprintf(b, sizeof b, "%d", (rng * i + 1) / 3);
    radar.drawString(b, cx + 3, cy - R * i / 3 - 1);
  }
  // home
  radar.drawFastHLine(cx - 3, cy, 7, G1); radar.drawFastVLine(cx, cy - 3, 7, G1);

  // aircraft
  int fi = focusIndex();
  bool blink = (millis() / 400) % 2;
  for (int i = 0; i < nUi; i++) {
    const Plane& p = ui[i];
    // dead-reckon: move the blip along its track since the last update (caps at 60 s)
    float hrs = min((millis() - dataAt) / 1000.0f, 60.0f) / 3600.0f;
    float tr = p.track * DEG_TO_RAD;
    float pn = p.n + p.gs * hrs * cosf(tr), pe = p.e + p.gs * hrs * sinf(tr);
    float d = sqrtf(pn * pn + pe * pe);
    float k = d > rng ? rng / d : 1.0f;
    int x = cx + lroundf(pe * k / rng * R), y = cy - lroundf(pn * k / rng * R);
    blipX[i] = x; blipY[i] = y + BAR_H;
    float since = fmodf(sweep - p.brg + 720.0f, 360.0f);
    uint16_t col = since < 40 ? G1 : since < 160 ? G2 : G3;
    if (i == fi) col = G1;
    if (p.emerg) col = blink ? RED : AMBER;
    float t = p.track * DEG_TO_RAD, ct = cosf(t), st = sinf(t);
    radar.fillTriangle(x + 6 * st, y - 6 * ct, x - 4 * st + 3.5f * ct, y + 4 * ct + 3.5f * st,
                       x - 4 * st - 3.5f * ct, y + 4 * ct - 3.5f * st, col);
    if (i == fi) {
      radar.drawRect(x - 9, y - 9, 19, 19, G1);
      radar.setTextColor(G1); radar.setTextDatum(ML_DATUM);
      radar.drawString(p.flight[0] ? p.flight : p.type, x + 12, y - 4);
    } else if (nUi <= 15 && p.flight[0]) {
      radar.setTextColor(G4); radar.setTextDatum(ML_DATUM);
      radar.drawString(p.flight, x + 7, y + 6);
    }
  }
  // beam
  float a = sweep * DEG_TO_RAD;
  radar.drawLine(cx, cy, cx + R * sinf(a), cy - R * cosf(a), G1);

  // corner info
  radar.setTextDatum(BL_DATUM); radar.setTextColor(G3);
  char b[24]; snprintf(b, sizeof b, "%d AC", nUi); radar.drawString(b, 2, RAD - 1);
  radar.setTextDatum(BR_DATUM);
  bool ok = strncmp(netStatus, "LIVE", 4) == 0 && lastFetchOk && millis() - lastFetchOk < 90000;
  radar.setTextColor(ok ? G3 : AMBER);
  radar.drawString(netStatus, RAD - 2, RAD - 1);

  radar.pushSprite(0, BAR_H);
}

static void drawPanel() {
  int fi = focusIndex();
  char l1[40], l2[40], l3[48];
  if (fi < 0) {
    strcpy(l1, "Scanning the skies...");
    snprintf(l2, sizeof l2, "%s", cityName[0] ? cityName : "");
    snprintf(l3, sizeof l3, "No aircraft within %d nm", RANGES[rangeIdx]);
  } else {
    const Plane& p = ui[fi];
    strlcpy(l1, planeName(p), sizeof l1);
    routeLine(p, l2, sizeof l2);
    char alt[12]; fmtThousands(alt, sizeof alt, p.alt);
    snprintf(l3, sizeof l3, "%.1fnm %s  %sft  %dkt %s", p.dist, compass8(p.brg), alt, p.gs,
             p.rate > 300 ? "^" : p.rate < -300 ? "v" : "");
  }
  char sig[96]; snprintf(sig, sizeof sig, "%s|%s|%s|%d", l1, l2, l3, fi >= 0 ? ui[fi].track : -1);
  if (strcmp(sig, panelSig) == 0) return;
  strlcpy(panelSig, sig, sizeof panelSig);

  panel.fillSprite(TFT_BLACK);
  panel.drawFastHLine(0, 0, 240, G4);
  int tx = 6;
  if (fi >= 0) {
    drawShape(panel, 26, PANEL_H / 2 + 1, 21, planeShape(ui[fi]), ui[fi].track, G1, G3);
    tx = 54;
  }
  panel.setTextDatum(TL_DATUM);
  panel.setTextColor(G1); panel.drawString(l1, tx, 3, 2);
  panel.setTextColor(G2); panel.drawString(l2, tx, 19, 2);
  panel.setTextColor(G3); panel.drawString(l3, tx, 37, 1);
  panel.pushSprite(0, PANEL_Y);
}

// ----- detail card -----
static void cardCell(int col, int row, const char* label, const char* value) {
  int x = col * 80, y = 252 + row * 34;
  tft.fillRect(x + 1, y + 1, 78, 32, TFT_BLACK);
  tft.drawRect(x, y, 80, 34, G5);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(G3, TFT_BLACK); tft.drawString(label, x + 5, y + 4, 1);
  tft.setTextColor(G1, TFT_BLACK); tft.drawString(value, x + 5, y + 15, 2);
}

static void drawCard(bool full) {
  int fi = -1;
  for (int i = 0; i < nUi; i++) if (strcmp(ui[i].hex, selectedHex) == 0) fi = i;
  if (fi < 0) {
    if (!cardLostAt) {
      cardLostAt = millis();
      tft.fillRect(0, 0, 240, BAR_H - 1, TFT_BLACK);
      tft.setTextDatum(MC_DATUM); tft.setTextColor(AMBER, TFT_BLACK);
      tft.drawString("SIGNAL LOST", 120, BAR_H / 2, 2);
    }
    return;
  }
  cardLostAt = 0;
  const Plane& p = ui[fi];
  if (full) tft.fillScreen(TFT_BLACK);

  // top bar
  tft.fillRect(0, 0, 240, BAR_H - 1, TFT_BLACK);
  tft.drawFastHLine(0, BAR_H - 1, 240, G4);
  tft.setTextDatum(ML_DATUM); tft.setTextColor(G2, TFT_BLACK); tft.drawString("< RADAR", 6, BAR_H / 2, 2);
  tft.setTextDatum(MR_DATUM); tft.setTextColor(G1, TFT_BLACK);
  tft.drawString(p.flight[0] ? p.flight : p.hex, 234, BAR_H / 2, 2);

  // silhouette (drawn in the radar sprite's top area, pushed as a window)
  radar.fillRect(0, 0, 240, 128, TFT_BLACK);
  for (int x = 0; x < 240; x += 20) for (int y = 4; y < 128; y += 20) radar.drawPixel(x + 10, y, G4);
  drawShape(radar, 120, 64, 46, planeShape(p), p.track, G1, G3);
  if (p.emerg) { radar.setTextDatum(TL_DATUM); radar.setTextColor(RED); radar.drawString("EMERGENCY", 4, 4, 2); }
  radar.pushSprite(0, BAR_H, 0, 0, 240, 128);

  // name + airline
  int y = BAR_H + 128;
  tft.fillRect(0, y, 240, 252 - y, TFT_BLACK);
  const char* name = planeName(p);
  tft.setTextDatum(TC_DATUM); tft.setTextColor(G1, TFT_BLACK);
  tft.drawString(name, 120, y + 2, tft.textWidth(name, 4) <= 232 ? 4 : 2);
  Route r; bool hasRoute = airlineCallsign(p.flight) && getRoute(p.flight, r);
  char sub[48];
  if (hasRoute && r.airline[0]) snprintf(sub, sizeof sub, "%s  %s", r.airline, p.reg);
  else snprintf(sub, sizeof sub, "%s", p.reg[0] ? p.reg : p.hex);
  tft.setTextColor(G3, TFT_BLACK); tft.drawString(sub, 120, y + 30, 2);

  // route
  int ry = y + 52;
  if (hasRoute && r.state == RT_OK) {
    tft.setTextColor(G1, TFT_BLACK);
    tft.setTextDatum(TC_DATUM); tft.drawString(r.org, 55, ry, 4); tft.drawString(r.dst, 185, ry, 4);
    tft.drawFastHLine(92, ry + 12, 50, G2);
    tft.fillTriangle(142, ry + 7, 142, ry + 17, 150, ry + 12, G2);
    tft.setTextColor(G3, TFT_BLACK);
    tft.drawString(r.orgCity, 55, ry + 26, 1); tft.drawString(r.dstCity, 185, ry + 26, 1);
  } else {
    tft.setTextColor(G3, TFT_BLACK);
    const char* why = !airlineCallsign(p.flight) ? "Private / general aviation flight"
                      : hasRoute ? "Route not published" : "Looking up route...";
    tft.drawString(why, 120, ry + 8, 2);
  }

  // stats grid
  char v[24], t[16];
  snprintf(v, sizeof v, "%.1fnm %s", p.dist, compass8(p.brg)); cardCell(0, 0, "DISTANCE", v);
  fmtThousands(t, sizeof t, p.alt); snprintf(v, sizeof v, "%s ft", t); cardCell(1, 0, "ALTITUDE", v);
  snprintf(v, sizeof v, "%d kt", p.gs); cardCell(2, 0, "GROUND SPD", v);
  snprintf(v, sizeof v, "%+d", p.rate); cardCell(0, 1, "VERT FPM", v);
  snprintf(v, sizeof v, "%03d", p.track); cardCell(1, 1, "HEADING", v);
  cardCell(2, 1, "SQUAWK", p.squawk[0] ? p.squawk : "----");
}

static void openCard(const char* hex) {
  strlcpy(selectedHex, hex, sizeof selectedHex);
  for (int i = 0; i < nUi; i++) if (strcmp(ui[i].hex, hex) == 0) wantRouteFor(&ui[i]);
  screen = SCR_CARD; cardLostAt = 0;
  drawCard(true); cardDrawnVersion = uiVersion;
}
static void closeCard() {
  selectedHex[0] = 0; screen = SCR_RADAR; panelSig[0] = 0;
  tft.fillScreen(TFT_BLACK);
}

// =====================================================================
// touch
// =====================================================================
// Touch chip shares the display's SPI bus on this board (TOUCH_CS 33); TFT_eSPI drives it.
static bool touched() { return tft.getTouchRawZ() > 350; }
static bool readRaw(int& rx, int& ry) {
  if (!touched()) return false;
  uint16_t x, y;
  tft.getTouchRaw(&x, &y);
  if (!touched()) return false;  // finger lifted mid-read: ignore the reading
  rx = x; ry = y;
  return true;
}
static bool readTouch(int& x, int& y) {
  int rx, ry;
  if (!cal.ok || !readRaw(rx, ry)) return false;
  int a = cal.swap ? ry : rx, b = cal.swap ? rx : ry;
  x = 20 + (long)(a - cal.ax0) * 200 / (cal.ax1 - cal.ax0);
  y = 20 + (long)(b - cal.b0) * 280 / (cal.b2 - cal.b0);
  x = constrain(x, 0, 239); y = constrain(y, 0, 319);
  return true;
}
static void waitTap(int tx, int ty, int& rx, int& ry) {
  tft.fillScreen(TFT_BLACK);
  tft.setTextDatum(MC_DATUM); tft.setTextColor(G1, TFT_BLACK);
  tft.drawString("TOUCH SETUP", 120, 140, 4);
  tft.setTextColor(G2, TFT_BLACK); tft.drawString("Tap the center of the +", 120, 175, 2);
  tft.drawFastHLine(tx - 12, ty, 25, G1); tft.drawFastVLine(tx, ty - 12, 25, G1);
  tft.drawCircle(tx, ty, 6, G1);
  while (touched()) delay(10);
  delay(300);
  for (;;) {
    long sx = 0, sy = 0; int n = 0, x, y;
    while (n < 64 && readRaw(x, y)) { sx += x; sy += y; n++; delay(5); }
    if (n >= 8) { rx = sx / n; ry = sy / n; break; }
    delay(10);
  }
  Serial.printf("cal tap (%d,%d) raw %d,%d\n", tx, ty, rx, ry);
  while (touched()) delay(10);
  delay(200);
}
static void calibrate() {
  int x0, y0, x1, y1, x2, y2;
  waitTap(20, 20, x0, y0);
  waitTap(220, 20, x1, y1);
  waitTap(20, 300, x2, y2);
  cal.swap = abs(y1 - y0) > abs(x1 - x0);
  cal.ax0 = cal.swap ? y0 : x0; cal.ax1 = cal.swap ? y1 : x1;
  cal.b0 = cal.swap ? x0 : y0; cal.b2 = cal.swap ? x2 : y2;
  cal.ok = cal.ax1 != cal.ax0 && cal.b2 != cal.b0;
  prefs.putBytes("cal", &cal, sizeof cal);
  tft.fillScreen(TFT_BLACK);
}

// =====================================================================
// WiFi / setup portal
// =====================================================================
// "35.5946", "35.5946 N", "-78.8", "78.8 W", "78.8W" -> signed degrees; NAN if unreadable
static float parseCoord(const char* s) {
  char* end; float v = strtof(s, &end);
  if (end == s) return NAN;
  for (const char* c = end; *c; c++) if (*c == 'W' || *c == 'w' || *c == 'S' || *c == 's') { v = -fabsf(v); break; }
  return v;
}

static void runPortal(bool forced) {
  WiFiManager wm;
  char latS[16] = "", lonS[16] = "";
  if (manualLoc) { snprintf(latS, sizeof latS, "%.4f", homeLat); snprintf(lonS, sizeof lonS, "%.4f", homeLon); }
  WiFiManagerParameter pInfo("<p>Location: leave blank to detect it automatically, or enter the latitude/longitude of the house (Google Maps: long-press the house).</p>");
  WiFiManagerParameter pLat("lat", "Latitude (e.g. 39.8283)", latS, 15);
  WiFiManagerParameter pLon("lon", "Longitude (e.g. -98.5795 or 98.5795 W)", lonS, 15);
  wm.addParameter(&pInfo); wm.addParameter(&pLat); wm.addParameter(&pLon);
  wm.setConfigPortalTimeout(0);   // setup page stays up until WiFi is saved
  wm.setConnectTimeout(12);
  wm.setConnectRetries(2);
  if (!forced) {               // log what the radio can hear (helps debug WiFi trouble)
    int n = WiFi.scanNetworks();
    for (int i = 0; i < n; i++) Serial.printf("wifi seen: %-24s %4d dBm ch%d\n", WiFi.SSID(i).c_str(), WiFi.RSSI(i), WiFi.channel(i));
    WiFi.scanDelete();
  }
  wm.setAPCallback([](WiFiManager*) {
    msgScreen("WIFI SETUP", "On your phone, join WiFi:", "PlaneRadar-Setup", "then pick your home WiFi", "(page: 192.168.4.1)");
  });
  bool ok = forced ? wm.startConfigPortal("PlaneRadar-Setup") : wm.autoConnect("PlaneRadar-Setup");
  const char* la = pLat.getValue(); const char* lo = pLon.getValue();
  float fla = parseCoord(la), flo = parseCoord(lo);
  if (la[0] && lo[0] && !isnan(fla) && !isnan(flo) && fabsf(fla) <= 90 && fabsf(flo) <= 180) {
    homeLat = fla; homeLon = flo; manualLoc = true;
    prefs.putFloat("lat", homeLat); prefs.putFloat("lon", homeLon); prefs.putBool("manual", true);
  } else if (manualLoc && forced) {
    manualLoc = false; prefs.putBool("manual", false);
  }
  if (!ok && !forced) { msgScreen("NO WIFI", "Restarting..."); delay(3000); ESP.restart(); }
}

// =====================================================================
// setup / loop
// =====================================================================
void setup() {
  Serial.begin(115200);
  WiFi.onEvent([](WiFiEvent_t, WiFiEventInfo_t info) {
    Serial.printf("wifi disconnect reason %d\n", info.wifi_sta_disconnected.reason);
  }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  pinMode(BOOT_BTN, INPUT_PULLUP);
  dataMx = xSemaphoreCreateMutex();
  tft.init(); tft.setRotation(0); tft.fillScreen(TFT_BLACK);
  msgScreen("PLANE RADAR", "Starting up...", FW_LABEL);


  prefs.begin("radar", false);
  cal.ok = false;
  if (prefs.getBytesLength("cal") == sizeof cal) prefs.getBytes("cal", &cal, sizeof cal);
  rangeIdx = constrain(prefs.getInt("range", 2), 0, NRANGES - 1);
  manualLoc = prefs.getBool("manual", false);
  if (manualLoc) { homeLat = prefs.getFloat("lat", NAN); homeLon = prefs.getFloat("lon", NAN); }
  if (!cal.ok) calibrate();

  msgScreen("PLANE RADAR", "Connecting to WiFi...");
  runPortal(false);
  msgScreen("PLANE RADAR", "Finding your location...");
  for (int i = 0; i < 3 && !geolocate(); i++) delay(1000);
  if (manualLoc) strlcpy(cityName, "Home", sizeof cityName);
  configTime(tzOffset, 0, "pool.ntp.org", "time.nist.gov");
  Serial.printf("home %.4f,%.4f %s tz %ld\n", homeLat, homeLon, cityName, tzOffset);

  radar.setColorDepth(8);
  if (!radar.createSprite(RAD, RAD)) Serial.println("radar sprite FAILED");
  panel.setColorDepth(8);
  if (!panel.createSprite(240, PANEL_H)) Serial.println("panel sprite FAILED");
  tft.fillScreen(TFT_BLACK);
  xTaskCreatePinnedToCore(netTask, "net", 12288, nullptr, 1, nullptr, 0);
}

void loop() {
  if (updating) {
    static bool shown = false;
    if (!shown) { shown = true; msgScreen("UPDATING", "Installing a new version", "Don't unplug me", "(about 1 minute)"); }
    delay(100);
    return;
  }
  // pull fresh data into the UI copy
  if (planesVersion != uiVersion) {
    xSemaphoreTake(dataMx, portMAX_DELAY);
    memcpy(ui, planes, nPlanes * sizeof(Plane)); nUi = nPlanes; uiVersion = planesVersion;
    xSemaphoreGive(dataMx);
  }

  // touch: act on the moment of contact; a 4 s hold re-runs touch setup
  static bool wasDown = false; static uint32_t downAt = 0;
  int x, y;
  bool down = readTouch(x, y);
  if (down && !wasDown) {
    downAt = millis();
    if (screen == SCR_RADAR) {
      if (y < BAR_H) { rangeIdx = (rangeIdx + 1) % NRANGES; prefs.putInt("range", rangeIdx); forceFetch = true; panelSig[0] = 0; }
      else if (y >= PANEL_Y) { int fi = focusIndex(); if (fi >= 0) openCard(ui[fi].hex); }
      else {
        int best = -1, bd = 22 * 22;
        for (int i = 0; i < nUi; i++) { int dx = blipX[i] - x, dy = blipY[i] - y; if (dx * dx + dy * dy < bd) { bd = dx * dx + dy * dy; best = i; } }
        if (best >= 0) openCard(ui[best].hex);
      }
    } else closeCard();
  }
  if (down && wasDown && millis() - downAt > 4000) { calibrate(); panelSig[0] = 0; down = false; }
  wasDown = down;

  // BOOT button held 2 s: WiFi / location setup
  static uint32_t bootAt = 0;
  if (digitalRead(BOOT_BTN) == LOW) {
    if (!bootAt) bootAt = millis();
    else if (millis() - bootAt > 2000) { runPortal(true); ESP.restart(); }
  } else bootAt = 0;

  if (screen == SCR_RADAR) {
    int fi = focusIndex();
    wantRouteFor(fi >= 0 ? &ui[fi] : nullptr);
    drawStatusBar();
    drawRadarFrame();
    drawPanel();
  } else {
    if (uiVersion != cardDrawnVersion) { drawCard(false); cardDrawnVersion = uiVersion; }
    static uint32_t routeCheck = 0; static int lastRouteState = -1;  // redraw once the route lookup lands
    if (millis() - routeCheck > 500) {
      routeCheck = millis();
      Route r; int st = -1;
      for (int i = 0; i < nUi; i++)
        if (strcmp(ui[i].hex, selectedHex) == 0 && getRoute(ui[i].flight, r)) st = r.state;
      if (st != lastRouteState) { lastRouteState = st; drawCard(false); }
    }
    if (cardLostAt && millis() - cardLostAt > 5000) closeCard();
    delay(20);
  }
}
