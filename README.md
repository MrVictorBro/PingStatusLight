# PingStatusLight v1.0.12

Experimental firmware for ESP8266 D1 Mini and WS2812B (D2 / GPIO4).

## First installation and upgrades

1. Merge the archive into the existing project. Keep the existing protected files.
2. In the PlatformIO terminal, run `pio run -e d1_mini`, then `pio run -e d1_mini -t upload`.
   The pre-build script embeds the web UI and CA archive in the firmware automatically.
   No `uploadfs` is needed. Do not upload a filesystem image during normal updates: it erases settings.
3. Restart the board. Connect to `PingStatusLight-XXXXXX` and open `http://192.168.4.1/`.
4. The AP password is `12341234`. The initial administrator is `admin`, with the same password `12341234`.
   Change the administrator password immediately. On upgrade, the previous factory password is migrated
   to the AP password; custom administrator passwords are preserved.
5. Configure the router in «Сеть», add HTTP/HTTPS URLs or IPv4 addresses in «Обзор».
   Edit addresses directly in the table; drag a row or choose its position in the LED selector.
   Save changes explicitly. Existing LED gaps remain until adding, deleting or moving a row,
   which renumbers the list sequentially from LED 1. No separate «Сайты» or strip preview is shown.
   Use «Найти Wi-Fi сети» to select a visible 2.4 GHz network by SSID and signal strength.
   Manual SSID entry remains available. The list shows up to 32 strongest distinct networks.
   After network settings are saved the device restarts and closes the AP upon successful connection.
6. Open `http://pingstatuslight.local/` or the assigned router IP address on the local network.

## Embedded assets and storage

- Edit HTML, CSS and JavaScript in `web/`. Replace `assets/certs.ar` to update the trusted CA bundle.
  PlatformIO runs `scripts/embed_web.py` before every build; generated headers stay in the build directory.
  The web server sends the embedded files directly from program flash, even if LittleFS is unavailable.
- LittleFS holds settings and the generated CA archive/index required by BearSSL CertStore.
  On boot, an absent or different CA archive is copied from program flash in small chunks and verified.
  Matching archives are not rewritten. BearSSL rebuilds the certificate index at boot.
- If LittleFS fails to mount, the firmware automatically formats it only when the entire partition is erased.
  A nonempty or unreadable partition is not formatted automatically, to protect existing settings.
  In that case the UI still works, but settings cannot be saved and HTTPS checks cannot run until storage is repaired.
  Back up recoverable settings before any manual filesystem erase or format.
- Legacy `data/www/` and `data/certs.ar` files are no longer used as build inputs. They may be removed from
  the local project. Existing copies on the device are harmless; they are not erased by this update.

## Notes

- The AP name and password are configured in `include/config.h` (`AP_SSID`, `AP_PASSWORD`).
  The initial administrator password and the factory reset password also use `AP_PASSWORD`.
  `AP_APPEND_CHIP_ID` controls the optional chip ID suffix. Keep the final SSID within 32 bytes and the
  WPA2 password between 8 and 63 characters. The default AP password is public; configure on a trusted network.
- The administration interface uses HTTP with Digest authentication; never expose it to the public Internet.
  Configuration traffic is not encrypted. Wi-Fi and admin credentials are stored in local flash.
- HTTPS monitoring verifies server certificates via BearSSL CertStore and waits for NTP time.
  The CA archive is the existing 119-root bundle from v1.0.2. Update it periodically.
- Checks are sequential; each site's interval starts after its previous check finishes. Network timeouts are not
  strict end-to-end deadlines. TLS handshakes and redirects can delay the UI and other checks.
- Bare IPv4 addresses use asynchronous ICMP Echo; HTTPS URLs use certificate-validated GET.
  HTTP URLs use plain TCP GET without following redirects, and HTTP 2xx/3xx count as reachable.
  HTTP and HTTPS 2xx/3xx count as reachable; slow responses still produce a warning.
  HTTPS continues to follow redirects and classifies the final response.
  HTTP and HTTPS codes 401 and 403 immediately set the resource offline.
  Other failures retain the previous failure/recovery rules.
  HTTP and ICMP do not require NTP or CA certificates.
  ICMP works without NTP or CA certificates. A host may block ICMP even when it offers working services.
  The same interval, timeout, slow threshold and failure/recovery settings apply to all three protocols.
- HTTPS response time includes DNS, TCP, TLS and any redirects up to the final headers, excluding cleanup.
  Total check time includes cleanup. ICMP response time is round-trip time; timeout is not a measured RTT.
  Use the final HTTPS URL to avoid unnecessary redirects. PlatformIO builds for 160 MHz to speed up TLS.
  HTTPS still uses synchronous operations; the timeout is not a strict deadline for the entire check.
- The dashboard combines live monitoring and editable resources in one compact table.
  Status updates do not replace the input fields or unsaved changes.
  «Обновить» queues an immediate check of every enabled saved resource, without clearing results or error counters.
  Checks run sequentially, and the next regular interval starts after each check. HTTPS waits for TLS readiness.
  The button is disabled while a manual sweep is pending or resource edits are unsaved.
  Hover over a result to see its status, details and total check time.
  The dashboard has no diagnostics, LED strip preview or status-counter cards.
- The «Система» page reports uptime, last reset reason and info, RTC boot count, current and sampled minimum heap,
  largest free block, fragmentation and CPU frequency. RTC boot count can reset after power loss.
  The sampled minimum is not a guaranteed allocator high-water mark. No flash writes are used for diagnostics.
  A changed boot count or decreased uptime is reported while the overview or system page remains open.
- The «Система» page has compact numeric inputs and a brightness slider. Monitoring fields share one desktop row.
  Colors are fixed to green, yellow and red; legacy color fields remain in the configuration for compatibility.
  Previously customized colors are ignored on load. Settings remain in LittleFS.
- Floating notifications report save results and manual check progress, with manual dismissal and automatic
  dismissal after completion (4 seconds for success, 8 seconds for errors).
- All resource checks pause during an asynchronous Wi-Fi scan. On ESP8266, AP connectivity can briefly fluctuate.
- Pending = blue; Wi-Fi unavailable = purple (blinks in AP mode); unassigned LEDs = off in normal operation.
- Use a suitable 5 V supply for the LED strip, common ground and a 3.3 V to 5 V logic level shifter.
- Factory reset clears saved configuration, not the web UI or CA archive.
- The 32-site limit is provisional and depends on available heap and configuration size.
- Firmware compilation and physical-device tests have not been performed in the generation environment.
