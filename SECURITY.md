# Security

## Reporting a vulnerability

Do not open a public issue. Use GitHub private reporting: the repository **Security** tab, then **Report a vulnerability**.

Describe what you found, how to reproduce it and which firmware version you used. You will get an answer as soon as possible; the project is maintained in spare time, so there are no guaranteed response times.

## Supported versions

Security fixes are made on the latest released version.

## Security model

The bridge is designed for a **trusted home network** and must not be exposed to the Internet.

Protections in place:

* a password is required before any change from the web interface, with HTTP Basic authentication and user `admin`;
* requests that change something must carry the `X-Bridge: 1` header, which another site cannot add without a CORS preflight that is never approved (CSRF protection);
* only requests whose `Host` header is the board IP address or `tv-ir-bridge.local` are answered (DNS rebinding protection);
* the WiFi setup network uses a random password on every boot, shown only on the display, and the setup page tests the network before saving it;
* data received from the TV, MQTT and the web is validated before use; TV WebSocket messages are limited to 15 KB and MQTT commands to a few characters;
* recovering the password requires physical access (BOOT button held for 10 seconds).

Known limits:

* the web interface uses plain HTTP: on the local network the password travels encoded, not encrypted;
* the LG TV certificate is self signed and is not verified;
* MQTT uses port 1883 without TLS: anyone who can publish to the broker can control the amplifier;
* passwords and keys are stored in clear in the board memory (unencrypted NVS): anyone holding the board can read them;
* firmware updates from the web are not signature checked: they are protected by the password only;
* the HomeSpan serial console on the USB port lets anyone with physical access change WiFi and pairings.
