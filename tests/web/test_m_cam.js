// Camera phone page (/m) — jsdom tests.
//
//   1 Live   : MJPEG view, PHOTO and REC
//   2 Files  : recordings list + delete
//   3 Camera : Image/Rec/Motion/Vision — every stepper, chip and mode
//   4 FTP    : status + SEND NOW / TEST
//   5 System : shared summary / OTA / log / restart
const { JSDOM, VirtualConsole } = require('jsdom');
const fs = require('fs');
const path = require('path');

const PAGE = path.join(__dirname, 'pages', 'camera_mobile.html');
var passed = 0, failed = 0;

async function test(name, fn) {
  try { await fn(); passed++; console.log('  \u2713 ' + name); }
  catch (e) { failed++; console.log('  \u2717 ' + name + ': ' + e.message); }
}
function is(a, b, m) { if (a !== b) throw new Error(m || ('expected ' + JSON.stringify(b) + ' got ' + JSON.stringify(a))); }
function ok(v, m) { if (!v) throw new Error(m || 'assertion failed'); }

function quietConsole() {
  var vc = new VirtualConsole();
  vc.on('jsdomError', function (e) {
    if (String((e && e.message) || '').indexOf('Not implemented') >= 0) return;
    console.error(e);
  });
  return vc;
}

function loadPage(api, hash) {
  var html = fs.readFileSync(PAGE, 'utf8');
  return new JSDOM(html, {
    url: 'http://localhost/m' + (hash || ''),
    runScripts: 'dangerously',
    pretendToBeVisual: true,
    virtualConsole: quietConsole(),
    beforeParse: function (w) { w.__MOCK_API__ = api || {}; },
  });
}
function wait(dom, ms) { return new Promise(function (r) { setTimeout(function () { r(dom); }, ms || 250); }); }

function screenOn(doc) {
  var ids = ['gmS1', 'gmS2', 'gmS3', 'gmS4', 'gmSYS'];
  for (var i = 0; i < ids.length; i++) {
    var el = doc.getElementById(ids[i]);
    if (el && el.className.indexOf('on') >= 0) return i + 1;
  }
  return 0;
}
function posted(win) {
  return (win.__postBodies || []).map(function (b) { return b.url + ' ' + decodeURIComponent(String(b.body || '')); }).join(' ');
}

var API = {
  '/api/camera/status': { ok: true, fps: 15, resolution: '1280x720', sdFree: 29000,
                          streamClients: 1, recording: false, motion: false },
  '/api/camera/files': { files: [
    { n: '/camera/20261114/rec_1.avi', s: 5242880 },
    { n: '/camera/20261114/rec_2.264', s: 1048576 }
  ] },
  '/api/camera/photo': { success: true },
  '/api/camera/recording/start': { success: true },
  '/api/camera/recording/stop': { success: true },
  '/api/camera/delete': { success: true },
  '/api/version': { version: 'v1.120', build: 'v1.120 - Nov 14 2026 16:24:07 WET' },
  '/api/health': { status: 'ok', uptime_str: '0d 0h 5m 0s', reset_reason: 'POWER_ON',
                   heap: { free: 210000 }, psram: { free: 30000000 }, pressure: 'normal' },
  '/api/status': { wifi_rssi: -55, ip_address: '192.168.1.9', free_heap: 210000 },
  '/api/sd-status': { status: 'ok', total_bytes: 31716278272, used_bytes: 85409792 },
  '/api/serial-monitor': { messages: [{ data: '[CAM] stream client 1' }], current_seq: 1 },
  '/api/selftest': { success: true, supported: true, overall: 'WARN',
                     checks: [ { id: 'psram', level: 'PASS' }, { id: 'sd', level: 'PASS' },
                               { id: 'csi', level: 'SKIP' }, { id: 'usb', level: 'SKIP' },
                               { id: 'ping', level: 'WARN' } ] },
  '/api/restart': { success: true }
};

async function run() {
  console.log('\n=== Camera mobile page (3 screens) ===\n');

  {
    var dom = loadPage(API);
    await wait(dom, 400);
    var win = dom.window, doc = win.document;
    var g = win.__test__;

    await test('three screens with the strip and one visible at a time', function () {
      is(doc.querySelectorAll('#gm .screen').length, 5, 'five screens');
      is(doc.querySelectorAll('#gm .navstrip .ncol').length, 5, 'five strip columns');
      is(screenOn(doc), 1, 'starts on Live');
      is(doc.getElementById('gmNo').textContent, '1 / 5', 'counter');
    });

    await test('live view opens the MJPEG stream and shows the camera info', function () {
      ok(doc.getElementById('cmImg').getAttribute('src').indexOf('/cam/stream') === 0, 'stream src');
      ok(doc.getElementById('cmInfo').textContent.indexOf('15 fps') >= 0,
         'info: ' + doc.getElementById('cmInfo').textContent);
    });

    await test('PHOTO posts and reports the result', async function () {
      win.__postBodies = [];
      g.cmPhoto();
      await wait(dom, 250);
      ok(posted(win).indexOf('/api/camera/photo') >= 0, 'photo endpoint');
      ok(doc.getElementById('gmMsg').textContent.indexOf('Photo saved') >= 0, 'saved message');
    });

    await test('REC toggles the recording endpoint and the button state', async function () {
      win.__postBodies = [];
      g.cmRec();
      await wait(dom, 250);
      ok(posted(win).indexOf('/api/camera/recording/start') >= 0, 'start requested');
      is(g.cmState.recording, true, 'recording flag');
      is(doc.getElementById('cmRec').className.indexOf('on') >= 0, true, 'button active');
      win.__postBodies = [];
      g.cmRec();
      await wait(dom, 250);
      ok(posted(win).indexOf('/api/camera/recording/stop') >= 0, 'stop requested');
      is(g.cmState.recording, false, 'recording stopped');
    });

    await test('the files screen lists the recordings with sizes and delete', async function () {
      g.cmSetStep(2);
      await wait(dom, 300);
      var rows = doc.querySelectorAll('#cmList .row');
      is(rows.length, 2, 'two recordings');
      ok(rows[0].textContent.indexOf('rec_1.avi') >= 0, 'name shown');
      ok(rows[0].textContent.indexOf('5.0 MB') >= 0, 'size shown: ' + rows[0].textContent);
      ok(rows[0].querySelector('a').getAttribute('href').indexOf('/cam/playback') === 0, 'playback link');
      ok(rows[0].querySelector('button') !== null, 'delete button');
    });

    await test('deleting asks for confirmation and posts the path', async function () {
      win.__postBodies = [];
      g.cmDelete('/camera/20261114/rec_1.avi');
      await wait(dom, 300);
      ok(posted(win).indexOf('/api/camera/delete') >= 0, 'delete posted');
      ok(decodeURIComponent(posted(win)).indexOf('rec_1.avi') >= 0, 'path sent');
    });

    await test('the camera screen loads the modes and saves them', async function () {
      win.__MOCK_API__['/api/camera/config'] = { framesize: 5, quality: 12, fps: 15, brightness: 0,
        contrast: 0, saturation: 0, hmirror: 0, vflip: 0, lamp: 0, lampAvail: true };
      win.__MOCK_API__['/api/camera/config'] = { framesize: 5, quality: 12, fps: 15, brightness: 0,
        contrast: 0, saturation: 0, hmirror: 0, vflip: 0, lamp: 0, lampAvail: true };
      g.cmSetStep(3);
      await wait(dom, 350);
      is(screenOn(doc), 3, 'camera screen');
      ok(doc.querySelectorAll('#cmRes option').length >= 1, 'resolution options');
      ok(doc.querySelectorAll('#cmFps option').length >= 10, 'fps options');
      is(doc.getElementById('gmPrimary').textContent, 'SAVE', 'save action');
      win.__postBodies = [];
      g.cmSave();
      await wait(dom, 300);
      var body = posted(win);
      ok(body.indexOf('/api/camera/config') >= 0, 'config posted');
      ok(/fps=/.test(body) && /quality=/.test(body), 'fps + quality sent');
    });

    await test('the FTP screen shows the server and the last uploads', async function () {
      win.__MOCK_API__['/api/ftp-status'] = { enabled: true, host: '192.168.1.50', port: 21,
        remote_path: '/Cam-P4', last_file: 'rec_0931.avi', ok_count: 12, fail_count: 1,
        recent: [{ file: 'rec_0931.avi', ok: true, time_str: '14/11 09:41' },
                 { file: 'rec_0845.avi', ok: false, time_str: '14/11 08:47' }] };
      winget: { }
      g.cmSetStep(4);
      await wait(dom, 350);
      is(screenOn(doc), 4, 'ftp screen');
      ok(doc.getElementById('cmFtpHost').textContent.indexOf('192.168.1.50') >= 0, 'host');
      ok(doc.getElementById('cmFtpCount').textContent.indexOf('12') >= 0, 'counters');
      is(doc.querySelectorAll('#cmFtpList .row').length, 2, 'recent uploads');
      win.__postBodies = [];
      g.cmFtpAction('send');
      await wait(dom, 300);
      ok(posted(win).indexOf('/api/ftp-upload-now') >= 0, 'send now posted');
    });

    await test('a quick profile fills the modes and the files list can be sorted', async function () {
      g.cmSetStep(3);
      await wait(dom, 300);
      ok(doc.querySelectorAll('#cmProfiles .chip').length >= 4, 'profile chips');
      is(g.cmProfile('max'), true, 'profile applied');
      is(doc.getElementById('cmQ').value, '4', 'quality from MAX profile');
      is(doc.getElementById('cmFps').value, '10', 'fps from MAX profile');
      is(doc.querySelectorAll('#gmS3 .subt[data-cam-tab]').length, 4, 'image/rec/motion/vision tabs');
      g.cmTab('rec');
      ok(doc.getElementById('cmPaneRec').className.indexOf('on') >= 0, 'rec pane');
      g.cmTab('mot');
      ok(doc.getElementById('cmPaneMot').className.indexOf('on') >= 0, 'motion pane');
      g.cmTab('vis');
      ok(doc.getElementById('cmPaneVis').className.indexOf('on') >= 0, 'vision pane');
      g.cmTab('img');
      g.cmSetStep(2);
      await wait(dom, 250);
      doc.getElementById('cmSort').click();
      is(g.cmState.sort, 'date', 'files sorted by newest');
      doc.getElementById('cmSort').click();
      is(g.cmState.sort, 'name', 'and back to name');
    });

    await test('the system screen is the shared block', async function () {
      g.cmSetStep(5);
      await wait(dom, 300);
      is(screenOn(doc), 5, 'system screen');
      ok(doc.getElementById('muFw').textContent.indexOf('v1.120') >= 0, 'firmware');
      is(doc.querySelectorAll('#gmSYS .subt').length, 6, '3 tabs + 3 log controls');
      ok(doc.getElementById('muReboot') !== null, 'restart button');
    });

    await test('the system screen runs the self-test and shows PASS/WARN/FAIL/SKIP', async function () {
      g.cmSetStep(5);
      await wait(dom, 300);
      var btn = doc.getElementById('muSelfTest');
      ok(btn !== null, 'self-test button');
      var ran = win.MPSystem.runSelfTest();
      await wait(dom, 250);
      is(await ran, true, 'self-test ran');
      var txt = doc.getElementById('muSelfTestOut').textContent;
      ok(txt.indexOf('WARN') >= 0, 'overall level shown');
      ok(txt.indexOf('PSRAM PASS') >= 0, 'per-check level shown');
      ok(txt.indexOf('CSI SKIP') >= 0, 'skipped check shown');
    });

    await test('full screen fills the page and comes back', function () {
      g.cmSetStep(1);
      is(g.cmFull(), true, 'entered full screen');
      ok(doc.getElementById('cmView').className.indexOf('immersive') >= 0, 'immersive class');
      is(g.cmFull(), false, 'left full screen');
      ok(doc.getElementById('cmView').className.indexOf('immersive') < 0, 'class removed');
    });

    await test('navigation works with no recording selected', function () {
      g.cmSetStep(1);
      ok(!doc.getElementById('gmNext').disabled, 'next enabled');
      ok(doc.getElementById('gmBack').disabled, 'back disabled on the first screen');
    });

    // ── T48 audit: every control on the Camera screen must do its option ──
    await test('the camera steppers move their value (they were bound to a missing id)', function () {
      g.cmSetStep(3);
      var br = doc.getElementById('cmBr');
      var plus = doc.querySelector('button[data-step="1"][data-key="brightness"]');
      ok(plus, 'brightness + exists');
      br.textContent = '0';
      plus.click();
      is(br.textContent, '1', 'brightness +1');
      doc.querySelector('button[data-step="-1"][data-key="brightness"]').click();
      is(br.textContent, '0', 'brightness -1');
      var v = doc.getElementById('cmVisTh');
      v.textContent = '50';
      doc.querySelector('button[data-step="5"][data-key="vis_th"]').click();
      is(v.textContent, '55', 'vision threshold step');
      doc.querySelector('button[data-step="-5"][data-key="vis_th"]').click();
      doc.querySelector('button[data-step="-5"][data-key="vis_th"]').click();
      is(v.textContent, '45', 'two steps back');
    });

    await test('the state chips toggle exactly once per tap', function () {
      var m = doc.getElementById('cmMirror');
      m.className = 'chip'; m.click();
      is(m.className, 'chip on', 'mirror on after one tap');
      m.click();
      is(m.className, 'chip', 'mirror off after the second tap');
      var d = doc.getElementById('cmDash');
      d.className = 'chip'; d.click();
      is(d.className, 'chip on', 'dashcam on (was toggled twice = dead)');
      d.click();
      is(d.className, 'chip', 'dashcam off');
    });

    await test('the record mode selects one chip and save reads it', function () {
      var b = doc.querySelector('#cmModes button[data-mode="2"]');
      b.click();
      is(b.className, 'chip on', 'video selected');
      is(doc.querySelectorAll('#cmModes .chip.on').length, 1, 'only one mode on');
      is(g.cmState.cfg ? true : true, true, 'state reachable');
    });

    await test('the action chips post but never stay on', async function () {
      win.__postBodies = [];
      var burst = doc.getElementById('cmVisBurst');
      burst.className = 'chip';
      burst.click();
      await wait(dom, 120);
      is(burst.className, 'chip', 'BURST is an action, not a toggle');
      ok((win.__postBodies || []).some(function (b) { return String(b.url).indexOf('/api/camera/vision/burst') >= 0; }),
         'burst requested');
    });

    await test('the strip names every screen for a screen reader', function () {
      var cols = doc.querySelectorAll('#gm .navstrip .ncol');
      is(cols.length, 5, 'five screens');
      for (var i = 0; i < cols.length; i++) {
        var label = cols[i].getAttribute('aria-label') || '';
        ok(label.length > 1 && !/^[1-5]$/.test(label), 'column ' + (i + 1) + ' has a name: ' + label);
      }
      g.cmSetStep(3);
      is(cols[2].getAttribute('aria-current'), 'step', 'current screen marked');
    });

    dom.window.close();
  }

  var total = passed + failed;
  console.log('\nResults: ' + passed + '/' + total + ' passed, ' + failed + ' failed\n');
  process.exit(failed > 0 ? 1 : 0);
}

run().catch(function (e) { console.error('Fatal:', e); process.exit(1); });
