# Contributing

Thanks for your interest! Reports, ideas and code are welcome.

## Reporting a problem

Open an [issue](../../issues/new/choose) and pick the matching template. For a malfunction, include:

* firmware version (at the bottom of the web interface) and board (V1 or V2);
* TV and amplifier models, and how the amplifier is wired (Control Bus, IR Emitter In, LED);
* what you expected and what happens;
* the event log from the web interface, or the output of `pio device monitor`.

Remove passwords, addresses and setup codes before pasting logs or configuration.

**Security vulnerabilities** must not go into a public issue: follow [SECURITY.md](SECURITY.md).

## Proposing a change

1. For larger changes, open an issue first so we can talk about it before you work on it.
2. Create a branch from `main`.
3. Check that both boards build:

   ```bash
   pio run -e waveshare_epaper_v2 -e waveshare_epaper_v1
   ```

4. If you touch screens, the web page or the Home Assistant integration, run the checking tools and update the images in `docs/`. See [docs/development.md](docs/development.md#checking-tools).
5. Update `CHANGELOG.md` under "Unreleased".
6. Open the pull request describing what changes and how you tested it. Say whether you tried it on a real board.

## Style

* C++ in the style of the existing code: 2 spaces, `camelCase` names.
* Code, comments, user interface and documentation in English.
* The V1 has little free space: consider making large features optional at build time.
* Every amplifier action goes through `src/amp.cpp`; every piece of data received from outside (TV, MQTT, web) must be validated.

## New integrations

Integrations for other TVs are especially welcome: the guide is in [docs/development.md](docs/development.md#adding-a-tv-type). Profiles for other amplifiers too, if you checked the codes on your own device.

## License of contributions

By submitting a contribution you agree that it is distributed under the same license as the project, [GPL 3.0 or later](LICENSE).
