#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClient.h>
#include <DHT.h>
#include <ESP8266WebServer.h>

// ====== KONFIGURASI ======
const char* WIFI_SSID     = "iPhone";      // ganti
const char* WIFI_PASSWORD = "samuelstvn";  // ganti

// Contoh: "http://192.168.1.10/aris" (tanpa slash di akhir)
String API_BASE = "http://172.20.10.2/aris"; // ganti sesuai server lokal
String SENSOR_NAME = "dht11-ruang1";           // opsional

// Pin dan tipe DHT
#define DHTPIN 2    // D4 pada NodeMCU = GPIO2
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

// Web server HTTP di ESP
ESP8266WebServer server(80);

// Cache pembacaan terakhir
float g_tempC = NAN;
float g_hum = NAN;
unsigned long g_lastReadMs = 0;

// Interval kirim data (ms)
unsigned long POST_INTERVAL_MS = 10000; // 10 detik
unsigned long lastPost = 0;

void connectWifi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Menghubungkan WiFi");
  int retries = 0;
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print('.');
    if (++retries > 60) break; // ~30 detik
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println();
    Serial.print("Terhubung: ");
    Serial.println(WiFi.localIP());
    Serial.print("Buka: http://");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println();
    Serial.println("Gagal konek WiFi");
  }
}

bool postReading(float tempC, float hum) {
  if (WiFi.status() != WL_CONNECTED) {
    connectWifi();
    if (WiFi.status() != WL_CONNECTED) return false;
  }
  WiFiClient client;
  HTTPClient http;
  String url = API_BASE + "/api/save.php";
  if (!http.begin(client, url)) {
    Serial.println("HTTP begin gagal");
    return false;
  }
  http.addHeader("Content-Type", "application/json");
  String payload = String("{\"sensor\":\"") + SENSOR_NAME + "\",\"temperature_c\":" + String(tempC, 2) + ",\"humidity_pct\":" + String(hum, 2) + "}";
  int code = http.POST(payload);
  Serial.print("POST "); Serial.print(url); Serial.print(" -> "); Serial.println(code);
  if (code > 0) {
    String resp = http.getString();
    Serial.println(resp);
  }
  http.end();
  return code == 200;
}

void handleRoot() {
  String page = F("<!doctype html><html><head><meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1'>");
  page += F("<title>DHT11 ESP8266</title><style>body{font-family:Arial;margin:16px;background:#0b1120;color:#e5e7eb} .card{background:#111827;border:1px solid rgba(255,255,255,.08);border-radius:12px;padding:16px;max-width:480px} .v{font-size:40px;font-weight:700} .lbl{color:#9ca3af;font-size:12px} button{background:#0ea5e9;color:#fff;border:none;border-radius:10px;padding:10px 14px;font-weight:600;cursor:pointer} .row{display:flex;gap:12px;flex-wrap:wrap}</style></head><body>");
  page += F("<div class='card'><h2>DHT11 - ESP8266</h2>");
  page += F("<div class='row'><div><div class='lbl'>Suhu (°C)</div><div id='t' class='v'>--</div></div><div><div class='lbl'>Kelembaban (%)</div><div id='h' class='v'>--</div></div></div>");
  page += F("<div class='lbl' id='ts'>-</div><br/><button onclick='refresh()'>Refresh</button></div>");
  page += F("<script>async function refresh(){try{let r=await fetch('/json',{cache:'no-store'});let j=await r.json();if(j&&j.ok&&j.data){document.getElementById('t').textContent=Number(j.data.temperature_c).toFixed(2);document.getElementById('h').textContent=Number(j.data.humidity_pct).toFixed(2);document.getElementById('ts').textContent=new Date(j.data.timestamp_ms).toLocaleString();}}catch(e){console.error(e)}};setInterval(refresh,5000);refresh();</script>");
  page += F("</body></html>");
  server.send(200, "text/html", page);
}

void handleJson() {
  String ip = WiFi.localIP().toString();
  String json = String("{\"ok\":true,\"data\":{") +
    "\"sensor\":\"" + SENSOR_NAME + "\"," +
    "\"temperature_c\":" + (isnan(g_tempC) ? String("null") : String(g_tempC, 2)) + "," +
    "\"humidity_pct\":" + (isnan(g_hum) ? String("null") : String(g_hum, 2)) + "," +
    "\"timestamp_ms\":" + String(g_lastReadMs) + "," +
    "\"ip\":\"" + ip + "\"}}";
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.send(200, "application/json", json);
}

void startWebServer() {
  server.on("/", handleRoot);
  server.on("/json", handleJson);
  server.onNotFound([](){ server.send(404, "text/plain", "Not found"); });
  server.begin();
  Serial.println("WebServer mulai di port 80");
}

void setup() {
  Serial.begin(115200);
  delay(200);
  dht.begin();
  connectWifi();
  startWebServer();
}

void loop() {
  // baca sensor
  float h = dht.readHumidity();
  float t = dht.readTemperature(); // Celsius

  if (isnan(h) || isnan(t)) {
    Serial.println("Gagal baca DHT!");
    delay(2000);
    return;
  }

  // simpan ke cache untuk ditampilkan di web
  g_hum = h;
  g_tempC = t;
  g_lastReadMs = millis();

  unsigned long now = millis();
  if (now - lastPost >= POST_INTERVAL_MS) {
    lastPost = now;
    Serial.print("Suhu: "); Serial.print(t); Serial.print(" C, Kelembaban: "); Serial.print(h); Serial.println(" %");
    bool ok = postReading(t, h);
    if (!ok) {
      Serial.println("Kirim gagal");
    }
  }

  server.handleClient();
  delay(200);
}


