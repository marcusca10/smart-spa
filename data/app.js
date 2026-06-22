// app.js — Smart-SPA web UI logic.
'use strict';

const $ = (sel) => document.querySelector(sel);
const $$ = (sel) => document.querySelectorAll(sel);
const DAYS = ['Sun', 'Mon', 'Tue', 'Wed', 'Thu', 'Fri', 'Sat'];

let useF = false;
let minC = 15, maxC = 40;
let suppressInput = false;
// Minutes the spa's local timezone is ahead of UTC (DST-aware, "now").
let currentOffMin = 0;

// ---------- Tabs + unsaved-change tracking ----------
const SETTINGS_TABS = ['config', 'schedule'];
let cfgDirty = false;   // form has edits not yet saved
let cfgLoaded = false;  // config has been fetched into the form at least once

function activeTab() {
  const el = document.querySelector('.page.active');
  return el ? el.id : 'dashboard';
}

function markDirty() {
  if (cfgDirty) return;
  cfgDirty = true;
  $('#saveBar').classList.remove('hidden');
}

function clearDirty() {
  cfgDirty = false;
  $('#saveBar').classList.add('hidden');
  $$('#config details').forEach((d) => { delete d.dataset.modified; });
}

// Collapse the configuration sections back to their default (only the first
// open) and forget which ones were edited. Called when navigating.
function resetConfigSections() {
  $$('#config details').forEach((d, i) => { d.open = (i === 0); });
}

// Mark the edited section so the accordion keeps it open while the user works.
function onCfgEdit(e) {
  markDirty();
  const sec = e.target.closest ? e.target.closest('details') : null;
  if (sec) sec.dataset.modified = 'true';
}

// Accordion: opening a configuration section collapses the others, except any
// section that has unsaved edits (so changes are never hidden by accident).
function initConfigAccordion() {
  const sections = $$('#config details');
  sections.forEach((d) => {
    d.addEventListener('toggle', () => {
      if (!d.open) return;
      sections.forEach((other) => {
        if (other !== d && other.open && other.dataset.modified !== 'true') {
          other.open = false;
        }
      });
    });
  });
}

function switchTab(name) {
  $$('.tab').forEach((x) => x.classList.toggle('active', x.dataset.tab === name));
  $$('.page').forEach((x) => x.classList.toggle('active', x.id === name));
  $('#notifBtn').classList.toggle('active', name === 'notifications');
  if (SETTINGS_TABS.includes(name) && !cfgLoaded) loadConfig();
  resetConfigSections();
  window.scrollTo({ top: 0, behavior: 'auto' });
}

// Navigate to a tab/page, prompting to save or discard unsaved config edits
// when leaving one of the settings sections.
async function gotoTab(target) {
  const cur = activeTab();
  if (target === cur) return;
  const leavingSettings =
    SETTINGS_TABS.includes(cur) && !SETTINGS_TABS.includes(target);
  if (leavingSettings && cfgDirty) {
    const choice = await confirmUnsaved();
    if (choice === 'cancel') return;
    if (choice === 'save') { await saveConfig(); return; }  // reboots
    if (choice === 'discard') await loadConfig();
  }
  switchTab(target);
}

$$('.tab').forEach((t) => {
  t.addEventListener('click', () => gotoTab(t.dataset.tab));
});

$('#notifBtn').addEventListener('click', () => gotoTab('notifications'));

// Jump to the configuration tab and expand the Network section so the user can
// finish Wi-Fi setup (used by the access-point-mode prompt).
async function openWifiSetup() {
  await gotoTab('config');
  const net = document.getElementById('netSection');
  if (!net) return;
  net.open = true;
  net.scrollIntoView({ behavior: 'smooth', block: 'start' });
  const ssid = $('#cfgForm').elements['wifiSsid'];
  if (ssid) setTimeout(() => ssid.focus({ preventScroll: true }), 350);
}

$('#apSetupBtn').addEventListener('click', openWifiSetup);

// Any edit inside the settings form flags it dirty and keeps its section open.
$('#cfgForm').addEventListener('input', onCfgEdit);
$('#cfgForm').addEventListener('change', onCfgEdit);
initConfigAccordion();

// Warn before closing/reloading the page with unsaved edits.
window.addEventListener('beforeunload', (e) => {
  if (cfgDirty) { e.preventDefault(); e.returnValue = ''; }
});


// ---------- Helpers ----------
const cToDisplay = (c) => (useF ? c * 9 / 5 + 32 : c);
const round1 = (n) => Math.round(n * 10) / 10;

async function command(params) {
  const body = new URLSearchParams(params);
  const r = await fetch('api/command', { method: 'POST', body });
  if (r.ok) render(await r.json());
}

// ---------- Dashboard rendering ----------
function render(s) {
  useF = s.temp.useFahrenheit;
  minC = s.temp.minC; maxC = s.temp.maxC;
  $('#tempUnit').textContent = useF ? '\u00b0F' : '\u00b0C';

  $('#waterTemp').textContent =
    s.temp.waterC != null ? Math.round(cToDisplay(s.temp.waterC)) : '--';
  $('#setpoint').textContent = round1(cToDisplay(s.temp.setpointC));
  $('#heaterTemp').textContent =
    s.temp.heaterC != null ? round1(cToDisplay(s.temp.heaterC)) + (useF ? '\u00b0F' : '\u00b0C') : '--';

  $('#heatingBadge').classList.toggle('hidden', !s.heating);
  $('#heatMode').checked = s.heatingEnabled;
  $('#unitToggle').checked = useF;

  // Pump 1 segmented buttons
  $$('#pump1Seg button').forEach((b) => {
    b.classList.toggle('active', Number(b.dataset.speed) === s.pump1Speed);
    b.style.display =
      Number(b.dataset.speed) <= s.pump1Speeds ? '' : 'none';
  });

  $('#pump2Row').style.display = s.hasPump2 ? '' : 'none';
  $('#ozoneRow').style.display = s.hasOzone ? '' : 'none';
  $('#rgbRow').classList.toggle('hidden', !s.lightRgb);

  if (!suppressInput) {
    $('#pump2').checked = s.pump2;
    $('#light').checked = s.light;
    $('#ozone').checked = s.ozone;
  }

  $('#powerW').textContent = s.powerW + ' W';
  $('#energy').textContent = s.energyKwh + ' kWh';
  $('#circ').textContent = s.circulation ? 'On' : 'Off';

  // Notifications (errors today; warnings / info can be added later)
  updateNotifications(s);

  // Connectivity
  const conn = $('#conn');
  conn.textContent = '\u25cf ' + (s.wifi ? s.ip : 'AP mode') +
    (s.mqtt ? ' \u2022 MQTT' : '');
  conn.className = 'conn ' + (s.wifi ? 'online' : 'offline');

  // Access-point mode: surface a prompt to finish Wi-Fi setup. The user opens
  // the Wi-Fi settings via the banner button (no automatic navigation).
  $('#apBanner').classList.toggle('hidden', !!s.wifi);

  // About tab (populated opportunistically from status)
  const setText = (id, v) => { const el = $('#' + id); if (el) el.textContent = v; };
  setText('aboutModel', s.model || '\u2014');
  setText('aboutFw', s.fwVersion || '\u2014');
  setText('aboutIp', s.wifi ? s.ip : 'AP mode');
  setText('aboutHost', cfgCache.hostname || location.hostname || '\u2014');
}

async function poll() {
  try {
    const r = await fetch('api/status');
    if (r.ok) render(await r.json());
  } catch (e) { /* offline */ }
}

// ---------- Dashboard controls ----------
$('#spUp').addEventListener('click', () =>
  command({ setpoint: stepSetpoint(+0.5) }));
$('#spDown').addEventListener('click', () =>
  command({ setpoint: stepSetpoint(-0.5) }));

function stepSetpoint(deltaDisplay) {
  // setpoint shown in display units; always send Celsius.
  let cur = parseFloat($('#setpoint').textContent);
  cur += deltaDisplay;
  let c = useF ? (cur - 32) * 5 / 9 : cur;
  c = Math.min(maxC, Math.max(minC, c));
  return round1(c);
}

$('#heatMode').addEventListener('change', (e) =>
  command({ heat: e.target.checked ? 1 : 0 }));
$('#unitToggle').addEventListener('change', (e) =>
  command({ unit: e.target.checked ? 'F' : 'C' }));

$$('#pump1Seg button').forEach((b) =>
  b.addEventListener('click', () => command({ pump1: b.dataset.speed })));

['pump2', 'light', 'ozone'].forEach((id) => {
  $('#' + id).addEventListener('change', (e) => {
    suppressInput = true;
    command({ [id]: e.target.checked ? 1 : 0 }).then(
      () => setTimeout(() => (suppressInput = false), 800));
  });
});

$('#rgb').addEventListener('change', (e) => {
  const v = e.target.value; // #rrggbb
  const r = parseInt(v.substr(1, 2), 16);
  const g = parseInt(v.substr(3, 2), 16);
  const b = parseInt(v.substr(5, 2), 16);
  command({ rgb: `${r},${g},${b}`, light: 1 });
});

// ---------- Timezone ----------
function populateTimezones() {
  const sel = $('#tzSel');
  if (sel.dataset.filled) return;
  (window.TIMEZONES || []).forEach((z) => {
    const o = document.createElement('option');
    o.value = z.name;
    o.textContent = z.name;
    o.dataset.tz = z.tz;
    sel.appendChild(o);
  });
  sel.dataset.filled = '1';
}

function tzPosix(name) {
  const z = (window.TIMEZONES || []).find((x) => x.name === name);
  return z ? z.tz : null;
}

// Minutes the given IANA zone is ahead of UTC right now (DST-aware).
function tzOffsetMin(tzName) {
  try {
    const d = new Date();
    const dtf = new Intl.DateTimeFormat('en-US', {
      timeZone: tzName, hourCycle: 'h23',
      year: 'numeric', month: '2-digit', day: '2-digit',
      hour: '2-digit', minute: '2-digit', second: '2-digit',
    });
    const p = {};
    for (const part of dtf.formatToParts(d)) p[part.type] = part.value;
    const asUTC = Date.UTC(+p.year, +p.month - 1, +p.day, +p.hour, +p.minute, +p.second);
    return Math.round((asUTC - d.getTime()) / 60000);
  } catch (e) { return 0; }
}

// Build a fixed-offset POSIX TZ string for zones not in our table (no DST).
function posixFromOffset(tzName) {
  const off = tzOffsetMin(tzName);
  const realSign = off >= 0 ? '+' : '-';
  const a = Math.abs(off);
  const hh = String(Math.floor(a / 60)).padStart(2, '0');
  const mm = String(a % 60).padStart(2, '0');
  const posSign = off > 0 ? '-' : '+';  // POSIX offset sign is inverted
  const posVal = (a % 60) ? `${Math.floor(a / 60)}:${mm}` : `${Math.floor(a / 60)}`;
  return `<${realSign}${hh}${mm}>${posSign}${posVal}`;
}

function selectTimezone(name, posix) {
  const sel = $('#tzSel');
  let opt = Array.from(sel.options).find((o) => o.value === name);
  if (!opt) {
    opt = document.createElement('option');
    opt.value = name || 'Custom';
    opt.textContent = (name || 'Custom') + ' (custom)';
    opt.dataset.tz = posix || tzPosix(name) || posixFromOffset(name || 'UTC');
    sel.appendChild(opt);
  }
  sel.value = opt.value;
  refreshOffset();
}

function refreshOffset() {
  const sel = $('#tzSel');
  currentOffMin = tzOffsetMin(sel.value || 'UTC');
  const opt = sel.options[sel.selectedIndex];
  const off = currentOffMin;
  const sign = off >= 0 ? '+' : '-';
  const a = Math.abs(off);
  const hh = String(Math.floor(a / 60)).padStart(2, '0');
  const mm = String(a % 60).padStart(2, '0');
  $('#tzInfo').textContent = opt
    ? `POSIX: ${opt.dataset.tz}  \u2022  current offset UTC${sign}${hh}:${mm}`
    : '';
}

$('#tzDetect').addEventListener('click', () => {
  let zone = 'UTC';
  try { zone = Intl.DateTimeFormat().resolvedOptions().timeZone || 'UTC'; } catch (e) {}
  const utc = collectSchedules();         // capture with the old offset
  selectTimezone(zone, tzPosix(zone));    // updates currentOffMin
  renderSchedules(utc);                   // re-display in the new local time
  markDirty();
});

$('#tzSel').addEventListener('change', () => {
  const utc = collectSchedules();
  refreshOffset();
  renderSchedules(utc);
});

// ---------- Configuration ----------
let cfgCache = {};

async function loadConfig() {
  const r = await fetch('api/config');
  if (!r.ok) return;
  const c = await r.json();
  cfgCache = c;

  populateTimezones();

  // Driver dropdown
  const sel = $('#driverSel');
  sel.innerHTML = '';
  (c.availableDrivers || []).forEach((id) => {
    const o = document.createElement('option');
    o.value = id; o.textContent = id;
    sel.appendChild(o);
  });

  // Display dropdown
  const dsel = $('#displaySel');
  dsel.innerHTML = '';
  (c.availableDisplays || []).forEach((id) => {
    const o = document.createElement('option');
    o.value = id; o.textContent = id;
    dsel.appendChild(o);
  });

  const form = $('#cfgForm');
  Object.keys(c).forEach((k) => {
    const el = form.elements[k];
    if (!el) return;
    if (el.type === 'checkbox') el.checked = !!c[k];
    else el.value = c[k];
  });

  selectTimezone(c.tzName, c.timezone);
  renderSchedules(c.schedules || []);

  cfgLoaded = true;
  clearDirty();
}

// ---------- Schedules (stored in UTC, edited in local time) ----------
function rotateMask(mask, shift) {
  let r = 0;
  for (let b = 0; b < 7; b++)
    if ((mask >> b) & 1) r |= (1 << (((b + shift) % 7 + 7) % 7));
  return r;
}

function utcToLocal(s) {
  const raw = s.startHour * 60 + s.startMinute + currentOffMin;
  const shift = Math.floor(raw / 1440);
  const min = ((raw % 1440) + 1440) % 1440;
  return { ...s, startHour: Math.floor(min / 60), startMinute: min % 60,
           daysMask: rotateMask(s.daysMask, shift) };
}

function localToUtc(s) {
  const raw = s.startHour * 60 + s.startMinute - currentOffMin;
  const shift = Math.floor(raw / 1440);
  const min = ((raw % 1440) + 1440) % 1440;
  return { ...s, startHour: Math.floor(min / 60), startMinute: min % 60,
           daysMask: rotateMask(s.daysMask, shift) };
}

function renderSchedules(utcList) {
  const wrap = $('#schedules');
  wrap.innerHTML = '';
  (utcList || []).forEach((s) => wrap.appendChild(scheduleEl(utcToLocal(s))));
}

function scheduleEl(s) {
  const div = document.createElement('div');
  div.className = 'sched';
  const start = String(s.startHour).padStart(2, '0') + ':' +
    String(s.startMinute).padStart(2, '0');
  div.innerHTML = `
    <label class="inline"><input type="checkbox" class="s-enabled" ${s.enabled ? 'checked' : ''}/> Enabled</label>
    <label>Start <input type="time" class="s-start" value="${start}"/></label>
    <label>Duration (min) <input type="number" class="s-dur" value="${s.durationMin}"/></label>
    <label class="inline"><input type="checkbox" class="s-filt" ${s.runFiltration ? 'checked' : ''}/> Filtration</label>
    <label class="inline"><input type="checkbox" class="s-heat" ${s.allowHeating ? 'checked' : ''}/> Allow heating</label>
    <div class="days"></div>
    <button type="button" class="secondary s-del">Remove</button>`;
  const days = div.querySelector('.days');
  DAYS.forEach((d, bit) => {
    const l = document.createElement('label');
    l.innerHTML = `${d}<input type="checkbox" class="s-day" data-bit="${bit}" ${(s.daysMask >> bit) & 1 ? 'checked' : ''}/>`;
    days.appendChild(l);
  });
  div.querySelector('.s-del').addEventListener('click', () => {
    div.remove();
    markDirty();
  });
  return div;
}

$('#addSchedule').addEventListener('click', () => {
  // New rows are entered in local time; conversion to UTC happens on save.
  $('#schedules').appendChild(scheduleEl({
    enabled: true, startHour: 8, startMinute: 0, durationMin: 60,
    daysMask: 0x7F, runFiltration: true, allowHeating: true,
  }));
  markDirty();
});

// Reads the (local-time) rows from the DOM and returns them converted to UTC.
function collectSchedules() {
  return Array.from($$('#schedules .sched')).map((div) => {
    const [h, m] = div.querySelector('.s-start').value.split(':').map(Number);
    let mask = 0;
    div.querySelectorAll('.s-day').forEach((c) => {
      if (c.checked) mask |= (1 << Number(c.dataset.bit));
    });
    const local = {
      enabled: div.querySelector('.s-enabled').checked,
      startHour: h || 0,
      startMinute: m || 0,
      durationMin: Number(div.querySelector('.s-dur').value) || 0,
      daysMask: mask,
      runFiltration: div.querySelector('.s-filt').checked,
      allowHeating: div.querySelector('.s-heat').checked,
    };
    return localToUtc(local);
  });
}

// ---------- Save / discard / modal ----------
async function saveConfig() {
  const form = $('#cfgForm');
  const out = { ...cfgCache };
  Array.from(form.elements).forEach((el) => {
    if (!el.name) return;
    if (el.type === 'checkbox') out[el.name] = el.checked;
    else if (el.type === 'number') out[el.name] = parseFloat(el.value);
    else out[el.name] = el.value;
  });

  // Timezone: store both the IANA name (for the UI) and the POSIX string
  // (used by the firmware).
  const tzOpt = $('#tzSel').options[$('#tzSel').selectedIndex];
  if (tzOpt) {
    out.tzName = tzOpt.value;
    out.timezone = tzOpt.dataset.tz || out.timezone;
  }

  out.schedules = collectSchedules();
  delete out.availableDrivers;
  delete out.availableDisplays;

  const target = {
    ssidChanged: (out.wifiSsid || '') !== (cfgCache.wifiSsid || ''),
    ssid: out.wifiSsid || '',
  };

  showReboot(reconnectPlan(target));
  let r;
  try {
    // Bound the request: the controller reboots right after replying, so the
    // response often never arrives and an un-bounded fetch would hang here,
    // leaving the reconnect loop (and its fallback link) to never start.
    const ctrl = new AbortController();
    const to = setTimeout(() => ctrl.abort(), RECONNECT.intervalMs);
    try {
      r = await fetch('api/config', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify(out),
        signal: ctrl.signal,
      });
    } finally {
      clearTimeout(to);
    }
  } catch (e) {
    // The connection almost always drops here: the controller reboots to apply
    // the new settings before the response reaches us, and a changed SSID moves
    // it to another network. Treat it as a pending reboot and verify by
    // reconnecting instead of reporting a false "save failed".
    clearDirty();
    verifyAfterReboot(target);
    return;
  }
  if (r.ok) {
    clearDirty();
    verifyAfterReboot(target);
  } else {
    hideReboot();
    toast(t('save.failed'), 'error');
  }
}

$('#cfgForm').addEventListener('submit', (e) => {
  e.preventDefault();
  saveConfig();
});

$('#discardBtn').addEventListener('click', () => loadConfig());

// ---------- Notification center ----------
// Builds the notification list from the current status. Errors are surfaced
// today; warnings and informational messages can be appended here later.
function buildNotifications(s) {
  const list = [];
  if (Array.isArray(s.errors)) {
    s.errors.forEach((e) => {
      const code = String(e.code).padStart(2, '0');
      list.push({
        level: 'error',
        title: 'E' + code + ' \u00b7 ' + (e.title || 'Error'),
        detail: t('notif.errorDetail'),
      });
    });
  }
  if (s && s.wifi === false) {
    list.push({
      level: 'info',
      title: t('ap.notif.title'),
      detail: t('ap.notif.detail'),
    });
  }
  return list;
}

const LEVEL_ICON = { error: '\u26A0\uFE0F', warning: '\u26A0\uFE0F', info: '\u2139\uFE0F' };

function updateNotifications(s) {
  const list = buildNotifications(s);

  // Badge: number of active messages.
  const badge = $('#notifBadge');
  badge.textContent = list.length > 99 ? '99+' : String(list.length);
  badge.classList.toggle('hidden', list.length === 0);

  // List on the notifications page.
  const wrap = $('#notifList');
  wrap.innerHTML = '';
  list.forEach((n) => {
    const item = document.createElement('div');
    item.className = 'notif-item ' + n.level;
    const ico = document.createElement('span');
    ico.className = 'notif-item-ico';
    ico.textContent = LEVEL_ICON[n.level] || LEVEL_ICON.info;
    const body = document.createElement('div');
    body.className = 'notif-item-body';
    const title = document.createElement('div');
    title.className = 'notif-item-title';
    title.textContent = n.title;
    body.appendChild(title);
    if (n.detail) {
      const detail = document.createElement('div');
      detail.className = 'notif-item-detail';
      detail.textContent = n.detail;
      body.appendChild(detail);
    }
    item.appendChild(ico);
    item.appendChild(body);
    wrap.appendChild(item);
  });
  $('#notifEmpty').classList.toggle('hidden', list.length !== 0);
}

// ---------- Reboot / reconnect overlay + toast ----------
// One place to tune how the page re-checks the controller after it reboots:
// probe every `intervalMs`, give up after `retries` attempts and offer a link.
const RECONNECT = { intervalMs: 2500, retries: 3 };

// Work out what to tell the user and where the controller will be reachable
// once it has rebooted, based on what was changed. Each scenario uses the
// address that is actually reachable in that state: the setup AP keeps its
// fixed IP, a Wi-Fi join is found by hostname (.local), and an ordinary save
// stays on the address you are already using.
function reconnectPlan(target) {
  if (target.factoryReset) {
    return {
      title: t('reconnect.reset.title'),
      intro: t('reconnect.reset.intro', DEVICE_DEFAULTS),
      steps: t('reconnect.reset.steps', DEVICE_DEFAULTS),
      url: 'http://' + DEVICE_DEFAULTS.apIp,
    };
  }
  if (target.ssidChanged) {
    const host = cfgCache.hostname || DEVICE_DEFAULTS.host;
    return {
      title: t('reconnect.ssid.title', { ssid: target.ssid }),
      intro: t('reconnect.ssid.intro', { ssid: target.ssid }),
      steps: t('reconnect.ssid.steps', { ssid: target.ssid }),
      url: 'http://' + host + '.local',
    };
  }
  return {
    title: t('reconnect.save.title'),
    intro: t('reconnect.save.intro'),
    steps: null,
    url: location.href,
  };
}

// Render the message-centre style card and open the overlay. The animated
// "reconnecting" hint is on while we are actively retrying.
function showReboot(plan) {
  $('#rebootTitle').textContent = plan.title || '';
  $('#rebootMsg').textContent = plan.intro || '';
  const ol = $('#rebootSteps');
  ol.innerHTML = '';
  (plan.steps || []).forEach((s) => {
    const li = document.createElement('li');
    li.textContent = s;
    ol.appendChild(li);
  });
  ol.classList.toggle('hidden', !(plan.steps && plan.steps.length));
  $('#rebootReconnectingText').textContent = t('reconnect.reconnecting');
  setReconnecting(true);
  $('#rebootLinkWrap').classList.add('hidden');
  $('#rebootOverlay').classList.remove('hidden');
}

// The reconnecting hint only shows while a retry is in progress.
function setReconnecting(on) {
  $('#rebootReconnecting').classList.toggle('hidden', !on);
}

// Out of retries: stop the hint and offer a direct link to the known address.
function showRebootLink(plan) {
  setReconnecting(false);
  $('#rebootLinkIntro').textContent = t('reconnect.linkIntro');
  const a = $('#rebootLink');
  a.textContent = plan.url;
  a.href = plan.url;
  $('#rebootLinkWrap').classList.remove('hidden');
}

function hideReboot() {
  $('#rebootOverlay').classList.add('hidden');
  setReconnecting(false);
  $('#rebootLinkWrap').classList.add('hidden');
}

let toastTimer = null;
function toast(msg, kind) {
  const t = $('#toast');
  t.textContent = msg;
  t.className = 'toast show' + (kind ? ' ' + kind : '');
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => {
    t.className = 'toast' + (kind ? ' ' + kind : '');
  }, 4000);
}

// After a save or reset the controller reboots. Show guidance, probe a few
// times, and confirm the outcome. If it never comes back to this page (it moved
// networks or dropped to setup mode), stop and offer a direct link instead.
function verifyAfterReboot(target) {
  const plan = reconnectPlan(target);
  showReboot(plan);
  let attempt = 0;
  const probe = async () => {
    try {
      // Bound each attempt: a probe against a rebooting controller can hang on
      // a stalled TCP connection, which would stop the retry count from
      // advancing and the fallback link from ever appearing.
      const ctrl = new AbortController();
      const to = setTimeout(() => ctrl.abort(), RECONNECT.intervalMs);
      let r;
      try {
        r = await fetch('api/status', { cache: 'no-store', signal: ctrl.signal });
      } finally {
        clearTimeout(to);
      }
      if (r.ok) { await onReconnected(target); return; }
    } catch (e) { /* still rebooting or timed out */ }
    attempt++;
    if (attempt >= RECONNECT.retries) { showRebootLink(plan); return; }
    setTimeout(probe, RECONNECT.intervalMs);
  };
  setTimeout(probe, RECONNECT.intervalMs);
}

// Reachable again after the reboot: refresh state and report the outcome. For
// an SSID change we compare what the device actually stored to confirm it stuck.
async function onReconnected(target) {
  hideReboot();
  await loadConfig();   // refreshes the form and cfgCache from the device
  poll();               // refreshes the dashboard
  if (target.factoryReset) {
    toast(t('save.resetOk'), 'ok');
  } else if (target.ssidChanged) {
    const ok = (cfgCache.wifiSsid || '') === target.ssid;
    toast(ok ? t('save.ssidOk', { ssid: target.ssid })
             : t('save.ssidMismatch', { ssid: target.ssid }),
          ok ? 'ok' : 'error');
  } else {
    toast(t('save.ok'), 'ok');
  }
}

// ---------- WiFi network scan (SSID picker) ----------
function signalLabel(rssi) {
  if (rssi >= -60) return 'excellent';
  if (rssi >= -70) return 'good';
  if (rssi >= -80) return 'fair';
  return 'weak';
}

function renderNetworks(nets) {
  const list = $('#ssidResults');
  list.innerHTML = '';
  if (!nets.length) {
    list.hidden = true;
    return;
  }
  nets.forEach((nw) => {
    const li = document.createElement('li');
    li.className = 'ssid-item';
    li.tabIndex = 0;
    li.setAttribute('role', 'button');
    const left = document.createElement('span');
    left.className = 'ssid-name';
    left.textContent = nw.ssid;
    const right = document.createElement('span');
    right.className = 'ssid-meta';
    right.textContent = (nw.secure ? '\uD83D\uDD12 ' : '') + signalLabel(nw.rssi);
    li.appendChild(left);
    li.appendChild(right);
    const pick = () => {
      const ssidInput = $('#cfgForm').elements['wifiSsid'];
      ssidInput.value = nw.ssid;
      ssidInput.dispatchEvent(new Event('input', { bubbles: true }));
      list.querySelectorAll('.ssid-item').forEach((el) =>
        el.classList.remove('selected'));
      li.classList.add('selected');
      const pw = $('#cfgForm').elements['wifiPassword'];
      if (pw) pw.focus();
    };
    li.addEventListener('click', pick);
    li.addEventListener('keydown', (e) => {
      if (e.key === 'Enter' || e.key === ' ') { e.preventDefault(); pick(); }
    });
    list.appendChild(li);
  });
  list.hidden = false;
}

async function scanWifi() {
  const btn = $('#scanWifiBtn');
  const status = $('#scanStatus');
  btn.disabled = true;
  status.textContent = t('scan.scanning');
  try {
    for (let attempt = 0; attempt < 15; attempt++) {
      const r = await fetch('api/wifi/scan');
      if (!r.ok) { status.textContent = t('scan.failed'); return; }
      const d = await r.json();
      if (d.scanning) {
        await new Promise((res) => setTimeout(res, 1000));
        continue;
      }
      const nets = (d.networks || []).sort((a, b) => b.rssi - a.rssi);
      renderNetworks(nets);
      status.textContent = nets.length
        ? t('scan.found', { n: nets.length })
        : t('scan.none');
      return;
    }
    status.textContent = t('scan.timeout');
  } catch (e) {
    status.textContent = t('scan.failed');
  } finally {
    btn.disabled = false;
  }
}

$('#scanWifiBtn').addEventListener('click', scanWifi);

// Generic confirm modal. Returns a promise resolving to the chosen button value.
function openModal({ title, message, buttons, requireCheck, checkText }) {
  const modal = $('#modal');
  $('#modalTitle').textContent = title || '';
  $('#modalMsg').textContent = message || '';
  const check = $('#modalCheck');
  const checkWrap = $('#modalCheckWrap');
  check.checked = false;
  check.onchange = null;
  if (requireCheck) {
    $('#modalCheckText').textContent = checkText || 'I understand';
    checkWrap.classList.remove('hidden');
  } else {
    checkWrap.classList.add('hidden');
  }
  const actions = $('#modalActions');
  actions.innerHTML = '';
  return new Promise((resolve) => {
    const close = (val) => {
      modal.classList.add('hidden');
      check.onchange = null;
      resolve(val);
    };
    buttons.forEach((b) => {
      const btn = document.createElement('button');
      btn.type = 'button';
      btn.className = b.class || 'secondary';
      btn.textContent = b.label;
      if (b.requireCheck) {
        btn.disabled = true;
        check.onchange = () => { btn.disabled = !check.checked; };
      }
      btn.addEventListener('click', () => close(b.value));
      actions.appendChild(btn);
    });
    modal.classList.remove('hidden');
  });
}

function confirmUnsaved() {
  return openModal({
    title: t('modal.unsaved.title'),
    message: t('modal.unsaved.message'),
    buttons: [
      { label: t('modal.cancel'), value: 'cancel', class: 'secondary' },
      { label: t('modal.discard'), value: 'discard', class: 'danger' },
      { label: t('modal.save'), value: 'save', class: 'primary' },
    ],
  });
}

// ---------- Factory reset ----------
$('#factoryResetBtn').addEventListener('click', async () => {
  const choice = await openModal({
    title: t('modal.reset.title'),
    message: t('modal.reset.message'),
    requireCheck: true,
    checkText: t('modal.reset.check'),
    buttons: [
      { label: t('modal.cancel'), value: 'cancel', class: 'secondary' },
      { label: t('modal.reset.confirm'), value: 'reset', class: 'danger', requireCheck: true },
    ],
  });
  if (choice !== 'reset') return;
  clearDirty();  // suppress the beforeunload warning
  // Show guidance first: the device reboots and drops the connection, so the
  // POST may hang. Fire it without awaiting and let the reconnect loop take over.
  verifyAfterReboot({ factoryReset: true });
  fetch('api/factory-reset', { method: 'POST' }).catch(() => {
    /* device reboots; the connection drops */
  });
});


// ---------- Boot ----------
// Apply translatable copy that lives statically in the markup.
function applyStaticText() {
  $('#apBannerTitle').textContent = t('ap.banner.title');
  $('#apBannerText').textContent = t('ap.banner.text');
  $('#apSetupBtn').textContent = t('ap.banner.button');
  $('#notifEmpty').textContent = t('notif.empty');
}

applyStaticText();
poll();
setInterval(poll, 2000);
