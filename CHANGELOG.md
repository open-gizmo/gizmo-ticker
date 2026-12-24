# Changelog

What changed in each release. New notes go under **Unreleased** while the work is done; a release moves them under its version, and the release workflow publishes that section as the GitHub release notes (it refuses to release a version without them).

## Unreleased

- On wide displays (such as 12 modules), the price and its daily change now fit together: when the full text is too wide, the ticker shows a shorter one, like `BTC $98,765 -1.2%`, if that one fits. Flash the new firmware to get it.
- On displays too narrow for that text (4 and 8 modules), the full text scrolls by, then the price alone stays still for 30 seconds, as precise as it fits: `98,765`, `125.4K` or `0.0236` on 4 modules, `$98,765.43` on 8. The display used to rest on the end of the text, with the price already gone. Flash the new firmware to get it.
- The matrix now says why the prices don't load: CoinGecko refused the API key, too many requests, or no internet. It used to say "Error while calling the API" for everything. Until the first prices arrive the message stays on, instead of showing once and leaving the matrix dark. Flash the new firmware to get it.
- After you change coin, a failed fetch shows its error. The matrix used to keep scrolling the prices of the old coin. Flash the new firmware to get it.
- With a refused API key, or too many requests, the ticker asks CoinGecko again every 6 minutes instead of every 30 seconds, so it doesn't use up your quota. A new key is still tried right away. Flash the new firmware to get it.
- While the ticker is connecting to your Wi-Fi, the matrix says so. It used to send you to a `Gizmo-Ticker` hotspot that wasn't open yet. Flash the new firmware to get it.
- The setup page of the hotspot no longer opens with an error message on top. Flash the new firmware to get it.
- **Reset saved settings** now says that it also forgets the API key and the Wi-Fi network, and the web app forgets the old settings with it, so saving can't bring them back. Flash the new firmware to get it.
- The API Key page says which key you need (a free CoinGecko Demo key) and where to get it. An API key with spaces, line breaks or accents is refused. Flash the new firmware to get it.
- Small fixes in the web app: the message about the restart shows every time you change the number of modules, the API Key page no longer says "No key saved yet" when it couldn't read the ticker, the button of the error page says where it goes, and some Italian accents are back. Flash the new firmware to get it.

## v1.3.1 - 2026-11-25

- gizmo-common v2.7.0: when the device sends an answer the web app can't read, it now shows an error ("The device sent an answer the app could not read.") instead of carrying on with empty values. Flash the new firmware to get it.
- gizmo-common v2.7.1: the web app writes "Wi-Fi" instead of "WiFi", on the tab and on the Wi-Fi setup page. Flash the new firmware to get it.

## v1.3.0 - 2026-11-18

- The ticker describes itself to AI agents: a Markdown guide at `http://gizmo-ticker.local/llms.txt` explains what it shows and how to read its settings, with its address filled in. Flash the new firmware to get it.
- New enclosure look: round screw ears at the corners that flow into the body with soft curves, like the other OpenGizmo gadgets, and a thinner 6 mm frame around the LEDs. It's a bit bigger (157.5 x 57.5 mm instead of 153.6 x 53.6) and stands on its two bottom ears instead of the rails. The four M3 x 8 screws go through the ears, outside the body, and sit flush in the back plate. The parts inside and the wiring are the same, so there's nothing to flash or rewire: print the new shell and back plate only if you want the new look.
- gizmo-common v2.6.0: the Wi-Fi setup page can no longer report a wrong password by mistake right after you send one, and the Wi-Fi status stops saying "connected" as soon as the network drops. Flash the new firmware to get it.

## v1.2.1 - 2026-11-14

- The **Device** tab shows the address that opens the device (`gizmo-ticker.local`). It showed the Wi-Fi's default name (`esp32s3-XXXXXX.local`), which doesn't open it.
- The router lists the device by its name (`gizmo-ticker`) instead of `esp32s3-XXXXXX`.
- gizmo-common v2.5.2.

## v1.2.0 - 2026-11-13

- A new Gizmo Ticker logo, a ₿ lit on an LED matrix, as the favicon and the phone's home-screen icon. The header shows it in both themes, whatever the coin (the coin still sets the accent color).
- The web app opens on the new **Ticker** page, with what the matrix shows (the visible values, the coin and number format, brightness and speed), instead of the WiFi page.
- The tabs follow the same order as every OpenGizmo app: Ticker, API Key, Device, WiFi.
- The **Device** tab (it was Settings) has the device details, the network, Restart, Forget network and Reset saved settings. Its first group is now **Info**.
- gizmo-common v2.5.1 and ui-vintage 0.9.51.

Flash it again from the website to get the new web app: the saved settings and Wi-Fi are kept.

## Earlier versions

See the [GitHub releases](https://github.com/open-gizmo/gizmo-ticker/releases) up to v1.1.0.
