// messages.js — Centralised, translation-ready UI copy for Smart-SPA.
//
// All user-facing wording lives here so it is easy to tweak in one place and
// ready for localisation: add another locale table below and set `i18nLocale`
// (e.g. from navigator.language). Strings may contain {placeholders} that are
// substituted by t(); a value may also be an array of strings (used for the
// step-by-step instructions on the reconnect screen).
'use strict';

// Device defaults referenced by the setup instructions. Keep in sync with the
// firmware (src/config/Config.h and src/net/WifiManager.cpp).
const DEVICE_DEFAULTS = {
  apSsid: 'Smart-SPA-Setup',
  apPass: 'spa12345',
  apIp: '192.168.4.1',
  host: 'smart-spa',
};

const MESSAGES = {
  en: {
    // ----- Save / toast feedback -----
    'save.saving': 'Saving...',
    'save.failed': 'Save failed - please try again.',
    'save.ok': 'Configuration saved.',
    'save.ssidOk': 'Saved - the spa is now connected to "{ssid}".',
    'save.ssidMismatch': 'Saved, but the spa is not on "{ssid}" yet - check the password and signal.',
    'save.resetOk': 'Factory reset complete - the spa is in setup mode.',

    // ----- Reboot / reconnect overlay -----
    // Shown while the controller reboots after a save or reset. The page probes
    // a few times (cadence set by RECONNECT in app.js); if it cannot reach the
    // controller here it offers a direct link to where it will be reachable.
    'reconnect.reconnecting': 'Reconnecting...',
    'reconnect.linkIntro': 'Not back yet? Open the spa directly:',

    'reconnect.save.title': 'Applying your settings',
    'reconnect.save.intro': 'The controller is restarting to apply your changes. This page reconnects on its own once it is back.',

    'reconnect.ssid.title': 'Joining "{ssid}"',
    'reconnect.ssid.intro': 'The spa is switching to your "{ssid}" network and will get a new address. Once this device is on the same network, open the spa using the link below.',
    'reconnect.ssid.steps': [
      'Make sure this device is also on the "{ssid}" network.',
    ],

    'reconnect.reset.title': 'Resetting to setup mode',
    'reconnect.reset.intro': 'The spa is erasing its settings and starting its own setup Wi-Fi "{apSsid}". Join that network to finish setup.',
    'reconnect.reset.steps': [
      'Open Wi-Fi settings and join "{apSsid}" (password: {apPass}).',
      'Then open the setup page using the link below.',
    ],

    // ----- Access-point banner / notification -----
    'ap.banner.title': 'Access-point mode',
    'ap.banner.text': 'The spa is not connected to Wi-Fi yet. Set up your network to finish.',
    'ap.banner.button': 'Set up Wi-Fi',
    'ap.notif.title': 'Access-point mode',
    'ap.notif.detail': 'Not connected to Wi-Fi - update the Wi-Fi settings to join your network.',

    // ----- Notifications -----
    'notif.empty': 'No notifications.',
    'notif.errorDetail': 'Active fault reported by the controller.',

    // ----- WiFi scan -----
    'scan.scanning': 'Scanning...',
    'scan.failed': 'Scan failed.',
    'scan.timeout': 'Scan timed out.',
    'scan.found': '{n} network(s) found - tap one to select.',
    'scan.none': 'No networks found.',

    // ----- Confirm dialogs -----
    'modal.cancel': 'Cancel',
    'modal.discard': 'Discard',
    'modal.save': 'Save',
    'modal.unsaved.title': 'Unsaved changes',
    'modal.unsaved.message': 'You have unsaved configuration changes. Save them before leaving this section?',
    'modal.reset.title': 'Factory reset',
    'modal.reset.message': 'This permanently erases every setting (WiFi, MQTT, schedules, calibration and credentials) and restarts with factory defaults. You will need to reconnect through the setup access point.',
    'modal.reset.check': 'I understand this cannot be undone',
    'modal.reset.confirm': 'Erase & reboot',
  },
};

// Active locale. Swap this (e.g. based on navigator.language) to localise.
let i18nLocale = 'en';

// Look up a message by key and substitute {placeholders}. Returns the key
// itself if it is missing so problems are obvious. Array values are returned
// with substitution applied to each element.
function t(key, vars) {
  const table = MESSAGES[i18nLocale] || MESSAGES.en;
  let v = table[key];
  if (v == null) v = MESSAGES.en[key];
  if (v == null) return key;
  const sub = (s) =>
    vars ? s.replace(/\{(\w+)\}/g, (m, k) => (vars[k] != null ? vars[k] : m)) : s;
  return Array.isArray(v) ? v.map(sub) : sub(v);
}
