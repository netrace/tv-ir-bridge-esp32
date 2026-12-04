// Regenerates the web interface screenshots in docs/ from web/index.html,
// with example data instead of a real board.
// Usage: node tools/docs_screenshots/shoot.js   (needs Playwright with Chromium)
const path = require('path');
const { chromium } = require('playwright');

const root = path.join(__dirname, '..', '..');
const page = path.join(root, 'web', 'index.html');
const docs = path.join(root, 'docs');

const device = {
  name: 'Cambridge Audio 540R', modulated: false, inverted: false,
  protocol: { headerMark: 4512, headerSpace: 4512, oneMark: 564, oneSpace: 1692, zeroMark: 564, zeroSpace: 564,
    trailMark: 564, bits: 32, frames: 1, constLength: true, gapUs: 108000, carrierHz: 38400,
    repeatMark: 0, repeatSpace: 0, repeatHeader: false },
  codes: { amp_on: 0x030302FD, amp_off: 0x0303827D, vol_up: 0x0303C03F, vol_down: 0x0303F807,
    mute_on: 0x030342BD, mute_off: 0x0303C23D, amp_toggle: 0x030330CF, mute_toggle: null },
};
const settings = {
  tvType: 'lg_webos', tvTypes: [{ id: 'lg_webos', name: 'LG webOS', defaultPort: 3001, hasPairing: true }],
  tvHost: '192.168.1.20', tvPort: 3001, homekitName: 'Cambridge Amp', homekitCode: '48273615',
  mqttEnabled: true, mqttHost: '192.168.1.10', mqttPort: 1883, mqttUser: 'mqtt', mqttPrefix: 'homeassistant',
  volumeReleaseMs: 200,
  guardEnabled: true, guardMinutes: 10, guardRespectManual: true, device, version: '0.9.0',
};
const status = {
  ampOn: true, muted: false, tvConfigured: true, tvConnected: true, tvPairingPrompt: false, tvVolume: 23,
  homekitPaired: true, mqtt: 'connected', passwordSet: true, ip: '192.168.1.57', hostname: 'tv-ir-bridge.local',
  rssi: -58, heap: 182000, uptime: 4300, matter: { paired: true, code: '3497-011-2332' },
  log: ['00:00:04 WiFi connected, IP 192.168.1.57', '00:00:05 MQTT connected to 192.168.1.10',
    '00:00:05 TV: LG webOS integration', '18:42:10 TV on', '18:42:10 IR AMP_ON from TV',
    '18:42:31 IR VOL_UP from TV', '18:42:31 IR VOL_UP from TV', '18:55:02 IR MUTE_ON from HomeKit',
    '18:55:09 IR MUTE_OFF from HomeKit'],
};
const SAMPLE_LIRCD = `begin remote
  name  EXAMPLE_AMP
  bits           16
  flags SPACE_ENC|CONST_LENGTH
  header       9000  4500
  one           560  1690
  zero          560   560
  ptrail        560
  pre_data_bits   16
  pre_data       0x10EF
  gap          108000
      begin codes
          KEY_POWER                0x08F7
          KEY_VOLUMEUP             0x58A7
          KEY_VOLUMEDOWN           0x7887
          KEY_MUTE                 0x6897
      end codes
end remote`;

async function open(browser, colorScheme) {
  const p = await browser.newPage({ viewport: { width: 460, height: 1000 }, deviceScaleFactor: 2, colorScheme });
  await p.route('http://bridge.test/**', r => {
    const u = r.request().url();
    if (u.endsWith('/')) return r.fulfill({ contentType: 'text/html', path: page });
    if (u.includes('/api/status')) return r.fulfill({ json: status });
    if (u.includes('/api/settings')) return r.fulfill({ json: settings });
    return r.fulfill({ json: { ok: true } });
  });
  await p.goto('http://bridge.test/');
  await p.waitForTimeout(700);
  return p;
}

// Screenshot from the top of section `from` to the bottom of section `to` (element ids).
async function shootSections(p, from, to, file) {
  const box = id => p.$eval('#' + id, s => { const r = s.getBoundingClientRect(); return { y: r.top + scrollY, h: r.height, x: r.left, w: r.width }; });
  const a = await box(from), b = await box(to);
  await p.screenshot({ path: path.join(docs, file), fullPage: true,
    clip: { x: a.x - 12, y: a.y - 12, width: a.w + 24, height: b.y + b.h - a.y + 24 } });
  console.log('docs/' + file);
}

(async () => {
  const browser = await chromium.launch();
  let p = await open(browser, 'light');
  await p.evaluate(() => { document.querySelector('header').style.position = 'static'; });
  await shootSections(p, 'status', 'status', 'web-status.png');
  await shootSections(p, 'tv', 'tv', 'web-settings.png');
  await p.evaluate(() => { document.getElementById('imp').open = true; });
  await p.fill('#lircd', SAMPLE_LIRCD);
  await p.click('text=Analyze');
  await shootSections(p, 'device', 'device', 'web-device.png');  // during a lircd import
  await p.close();
  p = await open(browser, 'dark');
  await p.evaluate(() => { document.querySelector('header').style.position = 'static'; });
  await shootSections(p, 'status', 'status', 'web-status-dark.png');
  await shootSections(p, 'homekit', 'ha', 'web-integrations.png');
  await browser.close();
})();
