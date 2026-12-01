#include "tv_source.h"

#include "settings.h"
#include "state.h"
#include "tv_lg_webos.h"

const TvType TV_TYPES[] = {
    {"lg_webos", "LG webOS", 3001, true, [] { return (TvSource *)new LgWebOsSource(); },
     "urn:lge-com:service:webos-second-screen:1", "airplay", "LG"},
};
const size_t TV_TYPE_COUNT = sizeof(TV_TYPES) / sizeof(TV_TYPES[0]);

static TvSource *active = nullptr;

const TvType *tvTypeFind(const char *id) {
  for (size_t i = 0; i < TV_TYPE_COUNT; i++) {
    if (!strcmp(TV_TYPES[i].id, id)) return &TV_TYPES[i];
  }
  return nullptr;
}

bool tvConfigured() {
  return tvTypeFind(settings.tvType.c_str()) && !settings.tvHost.isEmpty();
}

void tvBegin(const TvEvents &events) {
  if (active || !tvConfigured()) return;
  const TvType *type = tvTypeFind(settings.tvType.c_str());
  active = type->create();
  logEvent("TV: %s integration", type->name);
  TvConfig config{settings.tvHost.c_str(), settings.tvPort};
  active->begin(config, events);
}

void tvLoop() {
  if (active) active->loop();
}

void tvForgetPairing() {
  if (active) active->forgetPairing();
}
