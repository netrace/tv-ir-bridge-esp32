#include "tv_discovery.h"

#include <ESPmDNS.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiUdp.h>

#include <vector>

#include "state.h"

namespace {

struct FoundTv {
  String ip;
  String name;
  String model;
  String location;  // UPnP description URL, used to fill a missing name
  String via;       // "SSDP" or "mDNS"
};

const IPAddress SSDP_GROUP(239, 255, 255, 250);
const uint16_t SSDP_PORT = 1900;
const uint32_t SSDP_WINDOW_MS = 4000;
const int SSDP_SENDS = 3;
const size_t MAX_TVS = 8;

WiFiUDP udp;
std::vector<FoundTv> found;
const TvType *searching = nullptr;
bool running = false;
uint32_t startedAt = 0;
uint32_t nextSend = 0;
int sends = 0;

FoundTv *byIp(const String &ip) {
  for (auto &tv : found)
    if (tv.ip == ip) return &tv;
  return nullptr;
}

String urlDecode(const String &in) {
  String out;
  for (size_t i = 0; i < in.length(); i++) {
    if (in[i] == '%' && i + 2 < in.length() && isxdigit(in[i + 1]) && isxdigit(in[i + 2])) {
      out += (char)strtol(in.substring(i + 1, i + 3).c_str(), nullptr, 16);
      i += 2;
    } else {
      out += in[i];
    }
  }
  return out;
}

// Value of an XML element in a short UPnP description, or "".
String xmlValue(const String &xml, const char *tag) {
  String open = String("<") + tag + ">", close = String("</") + tag + ">";
  int a = xml.indexOf(open);
  if (a < 0) return "";
  a += open.length();
  int b = xml.indexOf(close, a);
  return b > a ? xml.substring(a, b) : "";
}

void sendSearch() {
  String msg = String("M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 2\r\nST: ") +
               searching->ssdpTarget + "\r\n\r\n";
  udp.beginPacket(SSDP_GROUP, SSDP_PORT);
  udp.write((const uint8_t *)msg.c_str(), msg.length());
  udp.endPacket();
}

void readResponses() {
  int size;
  while ((size = udp.parsePacket()) > 0) {
    char buf[1024];
    int len = udp.read(buf, sizeof(buf) - 1);
    if (len <= 0) continue;
    buf[len] = 0;
    String ip = udp.remoteIP().toString();
    if (found.size() >= MAX_TVS && !byIp(ip)) continue;

    String text(buf), st, location, name, server;
    int pos = 0;
    while (pos < (int)text.length()) {
      int eol = text.indexOf('\n', pos);
      if (eol < 0) eol = text.length();
      String line = text.substring(pos, eol);
      line.trim();
      pos = eol + 1;
      int colon = line.indexOf(':');
      if (colon <= 0) continue;
      String key = line.substring(0, colon);
      key.toLowerCase();
      String value = line.substring(colon + 1);
      value.trim();
      if (key == "st") st = value;
      else if (key == "location") location = value;
      else if (key == "server") server = value;
      else if (key == "dlnadevicename.lge.com") name = urlDecode(value);
    }
    if (st != searching->ssdpTarget) continue;  // answers to other searches

    FoundTv *tv = byIp(ip);
    if (!tv) {
      found.push_back({ip, "", "", "", "SSDP"});
      tv = &found.back();
    }
    if (tv->name.isEmpty() && name.length()) tv->name = name.substring(0, 64);
    if (tv->location.isEmpty() && location.startsWith("http://")) tv->location = location.substring(0, 160);
    if (tv->model.isEmpty() && server.length()) tv->model = server.substring(0, 64);
  }
}

void browseMdns() {
  if (!searching->mdnsService) return;
  int n = MDNS.queryService(searching->mdnsService, "tcp");  // blocks up to about 3 s
  for (int i = 0; i < n && found.size() < MAX_TVS; i++) {
    String manufacturer = MDNS.txt(i, "manufacturer");
    if (manufacturer.indexOf(searching->mdnsManufacturer) < 0) continue;
    String ip = MDNS.address(i).toString();
    FoundTv *tv = byIp(ip);
    if (!tv) {
      found.push_back({ip, "", "", "", "mDNS"});
      tv = &found.back();
    } else {
      tv->via += " + mDNS";
    }
    if (tv->name.isEmpty()) tv->name = MDNS.hostname(i).substring(0, 64);
    String model = MDNS.txt(i, "model");
    if (model.length()) tv->model = model.substring(0, 64);
  }
}

// Fills missing names from the UPnP description (only private addresses).
void describe() {
  for (auto &tv : found) {
    if (tv.name.length() || tv.location.isEmpty()) continue;
    IPAddress addr;
    String host = tv.location.substring(7);  // after "http://"
    int end = host.length();
    for (char sep : {':', '/'}) {
      int at = host.indexOf(sep);
      if (at >= 0 && at < end) end = at;
    }
    host = host.substring(0, end);
    if (!addr.fromString(host) || host != tv.ip) continue;  // only the address that answered
    HTTPClient http;
    http.setTimeout(1500);
    http.setConnectTimeout(1500);
    if (!http.begin(tv.location)) continue;
    if (http.GET() == 200) {
      String xml = http.getString().substring(0, 4096);
      tv.name = xmlValue(xml, "friendlyName").substring(0, 64);
      String model = xmlValue(xml, "modelName");
      if (model.length()) tv.model = model.substring(0, 64);
    }
    http.end();
  }
}

}  // namespace

void tvDiscoveryStart(const TvType &type) {
  if (running || !type.ssdpTarget || WiFi.status() != WL_CONNECTED) return;
  searching = &type;
  found.clear();
  udp.stop();
  udp.begin(0);
  running = true;
  startedAt = millis();
  nextSend = startedAt;
  sends = 0;
  logEvent("TV discovery started (%s)", type.name);
}

void tvDiscoveryLoop() {
  if (!running) return;
  uint32_t now = millis();
  if (sends < SSDP_SENDS && (int32_t)(now - nextSend) >= 0) {
    sendSearch();
    sends++;
    nextSend = now + 500;
  }
  readResponses();
  if (now - startedAt < SSDP_WINDOW_MS) return;

  udp.stop();
  browseMdns();
  describe();
  running = false;
  logEvent("TV discovery: %u found", (unsigned)found.size());
}

void tvDiscoveryJson(JsonObject out) {
  out["running"] = running;
  JsonArray list = out["tvs"].to<JsonArray>();
  if (running) return;
  for (auto &tv : found) {
    JsonObject o = list.add<JsonObject>();
    o["ip"] = tv.ip;
    o["name"] = tv.name.length() ? tv.name : String("TV");
    o["model"] = tv.model;
    o["via"] = tv.via;
  }
}
