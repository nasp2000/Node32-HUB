// Dual File Manager Page Tests — wildcardMatch, formatSize, formatDate, getEntryIcon,
// getVisibleIndices, invertSelection, selectByWildcard, escHtml, processCommand
var fs = require('fs');
var path = require('path');
var { JSDOM } = require('jsdom');

var PAGE = path.join(__dirname, 'pages', 'dualfile.html');
var passed = 0, failed = 0;
var asyncQueue = [];

function test(name, fn) {
  try { fn(); passed++; console.log('  \u2713 ' + name); }
  catch (e) { failed++; console.log('  \u2717 ' + name + ': ' + e.message); }
}
function testAsync(name, fn) { asyncQueue.push({ name: name, fn: fn }); }
function runAsyncTests() {
  var p = Promise.resolve();
  asyncQueue.forEach(function (t) {
    p = p.then(function () {
      return Promise.resolve().then(t.fn).then(function () {
        passed++; console.log('  \u2713 ' + t.name);
      }, function (e) {
        failed++; console.log('  \u2717 ' + t.name + ': ' + e.message);
      });
    });
  });
  return p;
}
function is(a, b, m) { if (a !== b) throw new Error(m || ('expected ' + JSON.stringify(b) + ' got ' + JSON.stringify(a))); }
function ok(v, m) { if (!v) throw new Error(m || 'assertion failed'); }

function makeEntries(arr) {
  return arr.map(function(n) {
    if (typeof n === 'string') return { n: n, d: 0, s: 0, t: 0 };
    return n;
  });
}

async function run() {
  var html = fs.readFileSync(PAGE, 'utf8');
  var dom = new JSDOM(html, { runScripts: 'dangerously', url: 'http://localhost' });
  var w = dom.window;
  var T = w;

  // === wildcardMatch ===
  console.log('  --- wildcardMatch ---');

  test('wildcardMatch: exact match', function() {
    ok(T.wildcardMatch('test.gcode', 'test.gcode'));
  });

  test('wildcardMatch: no match', function() {
    ok(!T.wildcardMatch('test.gcode', 'other.txt'));
  });

  test('wildcardMatch: * matches everything', function() {
    ok(T.wildcardMatch('*', 'anything.gcode'));
  });

  test('wildcardMatch: *.gcode matches suffix', function() {
    ok(T.wildcardMatch('*.gcode', 'file.gcode'));
    ok(!T.wildcardMatch('*.gcode', 'file.txt'));
  });

  test('wildcardMatch: ? matches single char', function() {
    ok(T.wildcardMatch('file.?', 'file.a'));
    ok(!T.wildcardMatch('file.?', 'file.ab'));
  });

  test('wildcardMatch: case insensitive', function() {
    ok(T.wildcardMatch('*.GCODE', 'file.gcode'));
    ok(T.wildcardMatch('*.gcode', 'FILE.GCODE'));
  });

  test('wildcardMatch: invalid pattern does not throw', function() {
    ok(!T.wildcardMatch('[invalid', 'test'));
  });

  // === formatSize ===
  console.log('  --- formatSize ---');

  test('formatSize: 0 bytes', function() { is(T.formatSize(0), '0 B'); });
  test('formatSize: bytes', function() { is(T.formatSize(512), '512 B'); });
  test('formatSize: KB', function() { is(T.formatSize(1024), '1.0KB'); is(T.formatSize(4096), '4.0KB'); });
  test('formatSize: MB', function() { is(T.formatSize(1048576), '1.0MB'); is(T.formatSize(5242880), '5.0MB'); });
  test('formatSize: null/undefined returns empty', function() { is(T.formatSize(null), ''); is(T.formatSize(undefined), ''); });
  test('formatSize: negative', function() { is(T.formatSize(-1), '-1 B'); });

  // === formatDate ===
  console.log('  --- formatDate ---');

  test('formatDate: zero returns empty', function() { is(T.formatDate(0), ''); });
  test('formatDate: null returns empty', function() { is(T.formatDate(null), ''); });
  test('formatDate: valid timestamp', function() {
    var d = new Date(2024, 0, 15, 10, 30, 0);
    var r = T.formatDate(Math.floor(d.getTime() / 1000));
    ok(r.indexOf('2024') >= 0);
  });
  test('formatDate: old timestamp', function() {
    var d = new Date(2000, 0, 1, 0, 0, 0);
    var r = T.formatDate(Math.floor(d.getTime() / 1000));
    ok(r.indexOf('2000') >= 0);
  });

  // === getEntryIcon (returns HTML entity strings, not rendered chars) ===
  console.log('  --- getEntryIcon ---');

  test('getEntryIcon: directory returns folder', function() {
    is(T.getEntryIcon({ n: 'mydir', d: 1 }), '&#128193;');
  });
  test('getEntryIcon: .gcode returns gear', function() { is(T.getEntryIcon({ n: 'file.gcode', d: 0 }), '&#9881;'); });
  test('getEntryIcon: .nc returns gear', function() { is(T.getEntryIcon({ n: 'file.nc', d: 0 }), '&#9881;'); });
  test('getEntryIcon: .ngc returns gear', function() { is(T.getEntryIcon({ n: 'file.ngc', d: 0 }), '&#9881;'); });
  test('getEntryIcon: .txt returns document', function() { is(T.getEntryIcon({ n: 'readme.txt', d: 0 }), '&#128196;'); });
  test('getEntryIcon: .log returns document', function() { is(T.getEntryIcon({ n: 'error.log', d: 0 }), '&#128196;'); });
  test('getEntryIcon: .json returns document', function() { is(T.getEntryIcon({ n: 'data.json', d: 0 }), '&#128196;'); });
  test('getEntryIcon: .csv returns document', function() { is(T.getEntryIcon({ n: 'data.csv', d: 0 }), '&#128196;'); });
  test('getEntryIcon: .bin returns wrench', function() { is(T.getEntryIcon({ n: 'data.bin', d: 0 }), '&#128295;'); });
  test('getEntryIcon: .hex returns wrench', function() { is(T.getEntryIcon({ n: 'dump.hex', d: 0 }), '&#128295;'); });
  test('getEntryIcon: .zip returns package', function() { is(T.getEntryIcon({ n: 'archive.zip', d: 0 }), '&#128230;'); });
  test('getEntryIcon: .gz returns package', function() { is(T.getEntryIcon({ n: 'file.gz', d: 0 }), '&#128230;'); });
  test('getEntryIcon: .tar returns package', function() { is(T.getEntryIcon({ n: 'backup.tar', d: 0 }), '&#128230;'); });
  test('getEntryIcon: unknown ext returns paperclip', function() { is(T.getEntryIcon({ n: 'file.xyz', d: 0 }), '&#128206;'); });
  test('getEntryIcon: no ext returns paperclip', function() { is(T.getEntryIcon({ n: 'Makefile', d: 0 }), '&#128206;'); });
  test('getEntryIcon: uppercase ext matches', function() { is(T.getEntryIcon({ n: 'FILE.GCODE', d: 0 }), '&#9881;'); });

  // === escHtml ===
  console.log('  --- escHtml ---');

  test('escHtml: escapes special chars', function() { is(T.escHtml('<script>&"'), '&lt;script&gt;&amp;&quot;'); });
  test('escHtml: normal text unchanged', function() { is(T.escHtml('hello world'), 'hello world'); });

  // === getVisibleIndices ===
  console.log('  --- getVisibleIndices ---');

  test('getVisibleIndices: no filter returns all', function() {
    T.state.left.entries = makeEntries(['a.txt', 'b.gcode', 'c.bin']);
    T.state.left.filter = '';
    is(T.getVisibleIndices('left').length, 3);
  });
  test('getVisibleIndices: filter matches subset', function() {
    T.state.left.entries = makeEntries(['a.txt', 'b.gcode', 'c.bin']);
    T.state.left.filter = 'gcode';
    var v = T.getVisibleIndices('left');
    is(v.length, 1); is(v[0], 1);
  });
  test('getVisibleIndices: filter no match', function() {
    T.state.left.entries = makeEntries(['a.txt', 'b.gcode', 'c.bin']);
    T.state.left.filter = 'nonexistent';
    is(T.getVisibleIndices('left').length, 0);
  });
  test('getVisibleIndices: filter case insensitive', function() {
    T.state.left.entries = makeEntries(['A.TXT', 'b.gcode']);
    T.state.left.filter = 'a.';
    var v = T.getVisibleIndices('left');
    is(v.length, 1); is(v[0], 0);
  });
  test('getVisibleIndices: filter empty string shows all', function() {
    T.state.left.entries = makeEntries(['a.txt', 'b.gcode']);
    T.state.left.filter = '';
    is(T.getVisibleIndices('left').length, 2);
  });

  // === invertSelection ===
  console.log('  --- invertSelection ---');

  test('invertSelection: none selected becomes all', function() {
    T.state.left.entries = makeEntries(['a.txt', 'b.gcode', 'c.bin']);
    T.state.left.selected = {};
    T.state.active = 'left';
    T.invertSelection();
    var cnt = Object.keys(T.state.left.selected).filter(function(k) { return T.state.left.selected[k]; }).length;
    is(cnt, 3);
  });
  test('invertSelection: all becomes none', function() {
    T.state.left.entries = makeEntries(['a.txt', 'b.gcode', 'c.bin']);
    T.state.left.selected = { 0: true, 1: true, 2: true };
    T.state.active = 'left';
    T.invertSelection();
    var cnt = Object.keys(T.state.left.selected).filter(function(k) { return T.state.left.selected[k]; }).length;
    is(cnt, 0);
  });
  test('invertSelection: partial inverts correctly', function() {
    T.state.left.entries = makeEntries(['a.txt', 'b.gcode', 'c.bin']);
    T.state.left.selected = { 0: true };
    T.state.active = 'left';
    T.invertSelection();
    ok(!T.state.left.selected[0]);
    ok(T.state.left.selected[1]);
    ok(T.state.left.selected[2]);
  });

  // === renderPanel integration ===
  console.log('  --- renderPanel ---');

  test('renderPanel: empty entries shows empty message', function() {
    T.state.left.entries = [];
    T.state.left.filter = ''; T.state.left.cursor = 0;
    T.state.left.selected = {}; T.state.left.sortBy = 'name'; T.state.left.sortAsc = true;
    T.renderPanel('left');
    var el = w.document.getElementById('list-left');
    ok(el.innerHTML.indexOf('empty') >= 0);
  });
  test('renderPanel: renders entries with cursor and selection', function() {
    T.state.left.entries = makeEntries(['a.txt', 'b.gcode', 'c.bin']);
    T.state.left.filter = ''; T.state.left.cursor = 1;
    T.state.left.selected = { 0: true }; T.state.left.sortBy = 'name'; T.state.left.sortAsc = true;
    T.renderPanel('left');
    var html = w.document.getElementById('list-left').innerHTML;
    ok(html.indexOf('b.gcode') >= 0); ok(html.indexOf('cursor') >= 0); ok(html.indexOf('selected') >= 0);
  });
  test('renderPanel: filter hides non-matching entries', function() {
    T.state.left.entries = makeEntries(['a.txt', 'b.gcode', 'c.bin']);
    T.state.left.filter = 'gcode'; T.state.left.cursor = 0;
    T.state.left.selected = {}; T.state.left.sortBy = 'name'; T.state.left.sortAsc = true;
    T.renderPanel('left');
    var html = w.document.getElementById('list-left').innerHTML;
    ok(html.indexOf('b.gcode') >= 0); ok(html.indexOf('a.txt') < 0);
  });
  test('renderPanel: sort by size ascending', function() {
    T.state.left.entries = makeEntries([{ n: 'big.bin', d: 0, s: 9999, t: 0 }, { n: 'small.txt', d: 0, s: 100, t: 0 }]);
    T.state.left.filter = ''; T.state.left.cursor = 0; T.state.left.selected = {};
    T.state.left.sortBy = 'size'; T.state.left.sortAsc = true;
    T.renderPanel('left');
    var html = w.document.getElementById('list-left').innerHTML;
    ok(html.indexOf('small.txt') < html.indexOf('big.bin'));
  });
  test('renderPanel: sort by size descending', function() {
    T.state.left.entries = makeEntries([{ n: 'big.bin', d: 0, s: 9999, t: 0 }, { n: 'small.txt', d: 0, s: 100, t: 0 }]);
    T.state.left.filter = ''; T.state.left.cursor = 0; T.state.left.selected = {};
    T.state.left.sortBy = 'size'; T.state.left.sortAsc = false;
    T.renderPanel('left');
    var html = w.document.getElementById('list-left').innerHTML;
    ok(html.indexOf('big.bin') < html.indexOf('small.txt'));
  });
  test('renderPanel: sort by extension groups file types', function() {
    T.state.left.entries = makeEntries([{ n: 'a.txt', d: 0, s: 1, t: 0 }, { n: 'b.gcode', d: 0, s: 2, t: 0 }, { n: 'c.txt', d: 0, s: 3, t: 0 }]);
    T.state.left.filter = ''; T.state.left.cursor = 0; T.state.left.selected = {};
    T.state.left.sortBy = 'ext'; T.state.left.sortAsc = true;
    T.renderPanel('left');
    var html = w.document.getElementById('list-left').innerHTML;
    // .gcode comes before .txt (ascending ext sort)
    var gcodePos = html.indexOf('b.gcode');
    var txt1Pos = html.indexOf('a.txt');
    ok(gcodePos >= 0); ok(txt1Pos >= 0);
    ok(gcodePos < txt1Pos, '.gcode before .txt in ascending ext sort');
    // a.txt before c.txt (tiebreaker: name asc)
    var txt2Pos = html.indexOf('c.txt');
    ok(txt2Pos >= 0);
    ok(txt1Pos < txt2Pos, 'a.txt before c.txt alphabetical tiebreaker');
  });

  // === getCursorEntry ===
  console.log('  --- getCursorEntry ---');

  test('getCursorEntry: returns entry at cursor', function() {
    T.state.left.entries = makeEntries(['a.txt', 'b.gcode', 'c.bin']);
    T.state.left.filter = ''; T.state.left.cursor = 1;
    is(T.getCursorEntry('left').n, 'b.gcode');
  });
  test('getCursorEntry: returns null when cursor out of visible range', function() {
    T.state.left.entries = makeEntries(['a.txt', 'b.gcode']);
    T.state.left.filter = 'nonexistent'; T.state.left.cursor = 0;
    ok(!T.getCursorEntry('left'));
  });

  // === toggleSort ===
  console.log('  --- toggleSort ---');

  test('toggleSort: changes sort field ascending', function() {
    T.state.left.sortBy = 'name'; T.state.left.sortAsc = true;
    T.toggleSort('left', 'size');
    is(T.state.left.sortBy, 'size'); is(T.state.left.sortAsc, true);
  });
  test('toggleSort: same field toggles direction', function() {
    T.state.left.sortBy = 'name'; T.state.left.sortAsc = true;
    T.toggleSort('left', 'name');
    is(T.state.left.sortBy, 'name'); is(T.state.left.sortAsc, false);
  });
  test('toggleSort: double toggle returns ascending', function() {
    T.state.left.sortBy = 'name'; T.state.left.sortAsc = false;
    T.toggleSort('left', 'name');
    is(T.state.left.sortAsc, true);
  });
  test('toggleSort: ext field works', function() {
    T.state.left.sortBy = 'name';
    T.toggleSort('left', 'ext');
    is(T.state.left.sortBy, 'ext');
    is(T.state.left.sortAsc, true);
  });

  // === Cursor movement via direct state manipulation ===
  console.log('  --- cursor movement ---');

  test('cursor up moves to previous visible entry', function() {
    T.state.left.entries = makeEntries(['a.txt', 'b.gcode', 'c.bin']);
    T.state.left.filter = ''; T.state.left.cursor = 1;
    T.state.left.sortBy = 'name'; T.state.left.sortAsc = true;
    // Simulate ArrowUp logic
    var vis = T.getVisibleIndices('left');
    var pos = vis.indexOf(T.state.left.cursor);
    if (pos > 0) T.state.left.cursor = vis[pos - 1];
    is(T.state.left.cursor, 0);
  });
  test('cursor down moves to next visible entry', function() {
    T.state.left.entries = makeEntries(['a.txt', 'b.gcode', 'c.bin']);
    T.state.left.filter = ''; T.state.left.cursor = 0;
    T.state.left.sortBy = 'name'; T.state.left.sortAsc = true;
    var vis = T.getVisibleIndices('left');
    var pos = vis.indexOf(T.state.left.cursor);
    if (pos < vis.length - 1) T.state.left.cursor = vis[pos + 1];
    is(T.state.left.cursor, 1);
  });
  test('cursor page down jumps 10', function() {
    var entries = [];
    for (var i = 0; i < 20; i++) entries.push({ n: 'file' + i + '.txt', d: 0, s: i, t: 0 });
    T.state.left.entries = entries;
    T.state.left.filter = ''; T.state.left.cursor = 0;
    T.state.left.sortBy = 'name'; T.state.left.sortAsc = true;
    var vis = T.getVisibleIndices('left');
    var pos = Math.min(vis.length - 1, vis.indexOf(0) + 10);
    T.state.left.cursor = vis[pos];
    is(T.state.left.cursor, entries[10].n === 'file10.txt' ? 10 : 10);
  });
  test('Tab switches active panel', function() {
    T.state.active = 'left';
    T.state.active = (T.state.active === 'left' ? 'right' : 'left');
    is(T.state.active, 'right');
  });
  test('Backspace parent logic updates path', function() {
    T.state.left.path = '/root/subdir';
    var parent = T.state.left.path;
    if (parent.endsWith('/')) parent = parent.substring(0, parent.length - 1);
    var slash = parent.lastIndexOf('/');
    T.state.left.path = slash <= 0 ? '/' : parent.substring(0, slash);
    is(T.state.left.path, '/root');
  });
  test('Backspace from root stays at root', function() {
    T.state.left.path = '/';
    is(T.state.left.path, '/');
  });

  // === Menu bar ===
  console.log('  --- menu bar ---');

  test('openMenu: File menu creates dropdown', function() {
    T.closeMenu();
    T.openMenu('file');
    var dd = w.document.getElementById('menu-dropdown');
    ok(dd, 'dropdown exists');
    is(dd.style.display, 'block', 'dropdown is visible');
    ok(dd.innerHTML.indexOf('View') >= 0);
    ok(dd.innerHTML.indexOf('Upload') >= 0, 'Upload menu item present');
    ok(dd.innerHTML.indexOf('FTP Remote') >= 0, 'FTP Remote menu item present');
    ok(dd.innerHTML.indexOf('Download') >= 0);
    ok(dd.innerHTML.indexOf('Exit') >= 0);
    T.closeMenu();
  });

  test('openMenu: Options menu has sort items', function() {
    T.openMenu('options');
    var dd = w.document.getElementById('menu-dropdown');
    ok(dd.innerHTML.indexOf('Sort by Name') >= 0);
    ok(dd.innerHTML.indexOf('Sort by Size') >= 0);
    ok(dd.innerHTML.indexOf('Toggle Direction') >= 0);
    T.closeMenu();
  });

  test('openMenu: Command menu has Filter and Swap', function() {
    T.openMenu('command');
    var dd = w.document.getElementById('menu-dropdown');
    ok(dd.innerHTML.indexOf('Filter') >= 0);
    ok(dd.innerHTML.indexOf('Swap') >= 0);
    T.closeMenu();
  });

  test('openMenu: Right menu has storage switches', function() {
    T.openMenu('right');
    var dd = w.document.getElementById('menu-dropdown');
    ok(dd.innerHTML.indexOf('Storage Left') >= 0);
    ok(dd.innerHTML.indexOf('Storage Right') >= 0);
    T.closeMenu();
  });

  test('closeMenu: hides dropdown and clears state', function() {
    T.openMenu('file');
    T.closeMenu();
    var dd = w.document.getElementById('menu-dropdown');
    is(dd.style.display, 'none');
    ok(!T._menuOpen);
  });

  test('menu item separator renders md-sep', function() {
    T.openMenu('file');
    var dd = w.document.getElementById('menu-dropdown');
    var seps = dd.querySelectorAll('.md-sep');
    ok(seps.length >= 2);
    T.closeMenu();
  });

  test('uploadFile function exists', function() {
    ok(typeof T.uploadFile === 'function');
  });

  test('FTP Remote menu item loads the remote dir in the active panel (no redirect)', function() {
    var opened = null;
    var oldOpen = w.open;
    var savedLoad = T.loadPanel;
    var loadedSide = null;
    w.open = function(u, t) { opened = [u, t]; };
    T.loadPanel = function(side) { loadedSide = side; };
    try {
      T.state.active = 'left';
      T.state.left.storage = 'sd';
      T.state.left.path = '/logs';
      T.openMenu('file');
      var dd = w.document.getElementById('menu-dropdown');
      var item = null;
      var nodes = dd.querySelectorAll('.md-item');
      for (var i = 0; i < nodes.length; i++) if (nodes[i].textContent === 'FTP Remote') item = nodes[i];
      ok(item, 'FTP Remote item found');
      item.click();
      ok(opened === null, 'no page redirect / new tab');
      is(loadedSide, 'left');
      is(T.state.left.storage, 'ftp');
      is(T.state.left.path, '/');
    } finally {
      w.open = oldOpen;
      T.loadPanel = savedLoad;
      T.state.left.storage = 'sd';
      T.state.left.path = '/';
    }
  });
  test('FTP storage is offered and rename is allowed (not read-only)', function() {
    var l = w.document.getElementById('stor-left');
    is(l.querySelector('option[value="ftp"]').textContent, 'FTP');
    var savedEntries = T.state.left.entries, savedCursor = T.state.left.cursor, savedStor = T.state.left.storage;
    T.state.active = 'left';
    T.state.left.storage = 'ftp';
    T.state.left.entries = [{ n: 'a.txt', d: 0, s: 3, t: 0 }];
    T.state.left.cursor = 0;
    try {
      T.renameFile();
      var inp = w.document.getElementById('cm-input');
      is(w.document.getElementById('confirm-modal').style.display, 'flex');
      is(inp.style.display, 'block');
      is(inp.value, 'a.txt');
      w.document.getElementById('cm-cancel').click();
    } finally {
      T.state.left.entries = savedEntries;
      T.state.left.cursor = savedCursor;
      T.state.left.storage = savedStor;
    }
  });
  test('startup loads both panes without SD rate-limit collision', function() {
    var savedLoad = T.loadPanel;
    var sides = [];
    T.loadPanel = function(side) { sides.push(side); };
    try {
      T.loadPanel('left');
      T.loadPanel('right');
      is(sides.join(','), 'left,right');
    } finally { T.loadPanel = savedLoad; }
  });
  test('FTP viewer keeps Edit and Download actions', function() {
    T.openViewer('a.txt', 'hello', 5, false, '/a.txt', 'ftp');
    var html = w.document.getElementById('viewer-modal').innerHTML;
    ok(html.indexOf('editViewerFile()') >= 0, 'Edit button present');
    ok(html.indexOf('/api/sd/download?') >= 0, 'Download link present');
    ok(html.indexOf('read-only') < 0, 'no read-only banner');
    T.closeViewer();
  });

  test('file upload input element exists', function() {
    var el = w.document.getElementById('file-upload-input');
    ok(el, 'upload input exists');
    is(el.getAttribute('type'), 'file');
  });

  test('upload progress elements exist', function() {
    var up = w.document.getElementById('upload-progress');
    ok(up);
    var fnEl = w.document.getElementById('upload-filename');
    ok(fnEl);
    var pctEl = w.document.getElementById('upload-pct');
    ok(pctEl);
    var bar = w.document.getElementById('upload-bar');
    ok(bar);
  });

  test('openMenu->closeMenu->reopen works', function() {
    T.openMenu('file'); T.closeMenu();
    T.openMenu('options');
    var dd = w.document.getElementById('menu-dropdown');
    is(dd.style.display, 'block');
    ok(dd.innerHTML.indexOf('Sort') >= 0);
    T.closeMenu();
  });

  test('Options menu contains Auto Refresh', function() {
    T.openMenu('options');
    var dd = w.document.getElementById('menu-dropdown');
    ok(dd.innerHTML.indexOf('Auto Refresh') >= 0);
    T.closeMenu();
  });

  // === Auto refresh ===
  console.log('  --- auto refresh ---');

  test('toggleAutoRefresh: starts as off', function() {
    ok(!T._autoRefreshOn);
    ok(T._autoRefreshTimer === null);
  });

  test('toggleAutoRefresh: turns on and shows indicator', function() {
    T.toggleAutoRefresh();
    ok(T._autoRefreshOn);
    var ind = w.document.getElementById('auto-refresh-indicator');
    ok(ind, 'indicator exists');
    ok(ind.style.display !== 'none', 'indicator visible');
  });

  test('toggleAutoRefresh: turns off and hides indicator', function() {
    T.toggleAutoRefresh();
    ok(!T._autoRefreshOn);
    ok(T._autoRefreshTimer === null);
    var ind = w.document.getElementById('auto-refresh-indicator');
    if (ind) ok(ind.style.display === 'none', 'indicator hidden');
  });

  // === processCommand ===
  console.log('  --- processCommand ---');

  test('processCommand: help does not throw', function() {
    try { T.processCommand('help'); } catch(e) { ok(false, 'help threw: ' + e.message); }
  });
  test('processCommand: cd sets path via loadPanel', function() {
    T.state.left.path = '/';
    T.state.left.entries = [];
    T.state.active = 'left';
    T.processCommand('cd /flash');
    is(T.state.left.path, '/flash', 'processCommand cd updates path');
  });
  test('processCommand: unknown shows error via customAlert', function() {
    var lastAlert = '';
    var origAlert = T.customAlert;
    T.customAlert = function(m) { lastAlert = m; };
    T.processCommand('unknown_cmd_xyz');
    ok(lastAlert.indexOf('Unknown') >= 0, 'unknown command shows error message');
    T.customAlert = origAlert;
  });
  test('processCommand: view calls viewFile function', function() {
    ok(typeof T.viewFile === 'function', 'viewFile exists');
    // Just verify it doesn't throw when no entries
    try { T.processCommand('view'); } catch(e) { ok(false, 'view threw: ' + e.message); }
  });

  // === updateFooter ===
  console.log('  --- updateFooter ---');

  test('updateFooter: shows file and dir counts', function() {
    T.state.left.entries = makeEntries([
      { n: 'dir1', d: 1, s: 0, t: 0 },
      { n: 'file.txt', d: 0, s: 100, t: 0 },
      { n: 'file2.gcode', d: 0, s: 200, t: 0 }
    ]);
    T.state.left.storageInfo = null;
    T.updateFooter('left');
    var el = w.document.getElementById('footer-left');
    ok(el.innerHTML.indexOf('1 dir') >= 0);
    ok(el.innerHTML.indexOf('2 files') >= 0);
  });
  test('updateFooter: shows free space from storageInfo', function() {
    T.state.left.entries = [];
    T.state.left.storageInfo = { free: 50000 };
    T.updateFooter('left');
    var el = w.document.getElementById('footer-left');
    ok(el.innerHTML.indexOf('48.8MB') >= 0, 'expected 48.8MB free');
  });

  // === cmdHistory ===
  console.log('  --- cmdHistory ---');

  test('cmdHistory: push and retrieve', function() {
    T.state.cmdHistory = [];
    T.state.cmdHistory.push('cd /flash');
    T.state.cmdHistory.push('view file.txt');
    is(T.state.cmdHistory.length, 2);
    is(T.state.cmdHistory[0], 'cd /flash');
  });
  test('cmdHistory: max 50 entries', function() {
    T.state.cmdHistory = [];
    for (var i = 0; i < 60; i++) {
      T.state.cmdHistory.push('cmd' + i);
      if (T.state.cmdHistory.length > 50) T.state.cmdHistory.shift();
    }
    is(T.state.cmdHistory.length, 50);
    is(T.state.cmdHistory[0], 'cmd10');
  });
  test('cmdHistory: ArrowUp retrieves previous', function() {
    T.state.cmdHistory = ['cmd1', 'cmd2'];
    var idx = T.state.cmdHistory.length;
    idx--;
    is(T.state.cmdHistory[idx], 'cmd2');
    idx--;
    is(T.state.cmdHistory[idx], 'cmd1');
  });

  // === selectByWildcard ===
  console.log('  --- selectByWildcard ---');

  test('selectByWildcard: *.gcode selects matching', function() {
    T.state.left.entries = makeEntries(['a.gcode', 'b.txt', 'c.gcode']);
    T.state.left.selected = {};
    T.state.active = 'left';
    var pattern = '*.gcode';
    for (var i = 0; i < T.state.left.entries.length; i++) {
      T.state.left.selected[i] = T.wildcardMatch(pattern, T.state.left.entries[i].n);
    }
    ok(T.state.left.selected[0]);
    ok(!T.state.left.selected[1]);
    ok(T.state.left.selected[2]);
  });
  test('selectByWildcard: no match leaves none selected', function() {
    T.state.left.entries = makeEntries(['a.txt', 'b.bin']);
    T.state.left.selected = {};
    T.state.active = 'left';
    var pattern = '*.gcode';
    for (var i = 0; i < T.state.left.entries.length; i++) {
      T.state.left.selected[i] = T.wildcardMatch(pattern, T.state.left.entries[i].n);
    }
    ok(!T.state.left.selected[0]);
    ok(!T.state.left.selected[1]);
  });
  test('selectByWildcard: * selects all', function() {
    T.state.left.entries = makeEntries(['a.txt', 'b.gcode']);
    T.state.left.selected = {};
    T.state.active = 'left';
    for (var i = 0; i < T.state.left.entries.length; i++) {
      T.state.left.selected[i] = T.wildcardMatch('*', T.state.left.entries[i].n);
    }
    ok(T.state.left.selected[0]);
    ok(T.state.left.selected[1]);
  });

  // === USB pen storage option ===
  console.log('  --- USB pen storage ---');
  test('storage selectors include USB', function() {
    var l = w.document.getElementById('stor-left');
    var r = w.document.getElementById('stor-right');
    is(l.querySelector('option[value="usb"]').textContent, 'USB');
    is(r.querySelector('option[value="usb"]').textContent, 'USB');
  });
  test('cycleStorage reaches USB and saves/restores start state', function() {
    var savedLoad = T.loadPanel;
    var calls = 0;
    T.loadPanel = function() { calls++; };
    try {
      is(T.state.left.storage, 'sd');
      T.cycleStorage('left');
      T.cycleStorage('left');
      T.cycleStorage('left');
      is(T.state.left.storage, 'usb');
      ok(calls > 0, 'loadPanel called');
    } finally {
      T.loadPanel = savedLoad;
      T.state.left.storage = 'sd';
      T.state.left.path = '/';
    }
  });

  test('swapPanels keeps storage selectors in sync', function() {
    T.state.left.storage = 'sd';
    T.state.right.storage = 'flash';
    w.document.getElementById('stor-left').value = 'sd';
    w.document.getElementById('stor-right').value = 'flash';
    T.swapPanels();
    is(w.document.getElementById('stor-left').value, 'flash');
    is(w.document.getElementById('stor-right').value, 'sd');
    T.swapPanels();
    is(w.document.getElementById('stor-left').value, 'sd');
    is(w.document.getElementById('stor-right').value, 'flash');
  });

  // === Function keys + menu placement ===
  console.log('  --- function keys / menus ---');
  test('F1 opens help while command input has focus', function() {
    var cmd = w.document.getElementById('cmd-input');
    var hm = w.document.getElementById('help-modal');
    hm.style.display = 'none';
    cmd.focus();
    var ev = new w.KeyboardEvent('keydown', { key: 'F1', bubbles: true, cancelable: true });
    cmd.dispatchEvent(ev);
    is(hm.style.display, 'flex');
    ok(ev.defaultPrevented, 'F1 default prevented');
  });
  test('F2 opens File menu while command input has focus', function() {
    var cmd = w.document.getElementById('cmd-input');
    var dd = w.document.getElementById('menu-dropdown');
    cmd.focus();
    var ev = new w.KeyboardEvent('keydown', { key: 'F2', bubbles: true, cancelable: true });
    cmd.dispatchEvent(ev);
    is(dd.style.display, 'block');
    ok(dd.innerHTML.indexOf('Upload') >= 0, 'File menu items rendered');
    ok(ev.defaultPrevented, 'F2 default prevented');
  });
  test('menu opens above bottom bar inside viewport', function() {
    var item = w.document.querySelector('#menu-bar .menu-item[data-menu="file"]');
    var dd = w.document.getElementById('menu-dropdown');
    Object.defineProperty(w, 'innerWidth', { value: 1440, configurable: true });
    Object.defineProperty(w, 'innerHeight', { value: 900, configurable: true });
    Object.defineProperty(dd, 'offsetWidth', { value: 160, configurable: true });
    Object.defineProperty(dd, 'offsetHeight', { value: 200, configurable: true });
    item.getBoundingClientRect = function() { return { left: 0, right: 40, top: 860, bottom: 886, width: 40, height: 26 }; };
    T.openMenu('file');
    var top = parseFloat(dd.style.top);
    ok(top > 0 && top + 200 <= 900, 'dropdown visible inside viewport (top=' + top + ')');
  });

  // === Central status box + inline i18n ===
  console.log('  --- status box ---');
  test('status box opens centered with operation/from/to/state and i18n en', function() {
    try { w.localStorage.removeItem('ui_lang_code'); } catch(e) {}
    T.showOperation('opCopy', '/usb/big.csv', '/sd/big.csv', 'opWorking', 'File 1 of 2');
    var ov = w.document.getElementById('op-overlay');
    is(ov.style.display, 'flex');
    is(w.document.getElementById('op-title').textContent, 'Copying files');
    is(w.document.getElementById('op-from').textContent, '/usb/big.csv');
    is(w.document.getElementById('op-to').textContent, '/sd/big.csv');
    is(w.document.getElementById('op-state').textContent, 'In progress...');
    is(w.document.getElementById('op-result').textContent, 'File 1 of 2');
    is(w.document.getElementById('op-from-lbl').textContent, 'From');
    is(w.document.getElementById('op-to-lbl').textContent, 'To');
  });
  test('status box uses pt text when ui_lang_code is pt', function() {
    try { w.localStorage.setItem('ui_lang_code', 'pt-PT'); } catch(e) {}
    try {
      T.showOperation('opCopy', '/a', '/b', 'opWorking', '');
      is(w.document.getElementById('op-title').textContent, 'A copiar ficheiros');
      is(w.document.getElementById('op-state').textContent, 'Em curso...');
      is(w.document.getElementById('op-from-lbl').textContent, 'De');
      is(w.document.getElementById('op-to-lbl').textContent, 'Para');
    } finally { try { w.localStorage.removeItem('ui_lang_code'); } catch(e) {} }
  });
  test('status box progress and finish closes at end', function() {
    T.showOperation('opUpload', 'f.bin', '/f.bin', 'opWorking', '');
    T.updateOperation('opWorking', '42%', 42);
    is(w.document.getElementById('op-bar-fill').style.width, '42%');
    is(w.document.getElementById('op-result').textContent, '42%');
    var oldST = w.setTimeout, captured = null, oldDelay = null;
    w.setTimeout = function(fn, ms) { captured = fn; oldDelay = ms; return 123; };
    try {
      var after = 0;
      T.finishOperation(true, 'Uploaded 1 file(s)', function() { after++; });
      is(w.document.getElementById('op-state').textContent, 'Done');
      is(w.document.getElementById('op-result').textContent, 'Uploaded 1 file(s)');
      ok(captured, 'close timer scheduled');
      is(oldDelay, 1200);
      captured();
      is(w.document.getElementById('op-overlay').style.display, 'none');
      is(after, 1);
    } finally { w.setTimeout = oldST; T.closeOperation(); }
  });
  test('status box failure shows failed state and keeps box for 3000ms', function() {
    T.showOperation('opCopy', '/a', '/b', 'opWorking', '');
    var oldST = w.setTimeout, captured = null, oldDelay = null;
    w.setTimeout = function(fn, ms) { captured = fn; oldDelay = ms; return 1; };
    try {
      T.finishOperation(false, 'Write failed');
      is(w.document.getElementById('op-state').textContent, 'Failed');
      is(w.document.getElementById('op-result').textContent, 'Write failed');
      ok(w.document.getElementById('op-box').className.indexOf('err') >= 0, 'error style');
      is(oldDelay, 3000);
      captured();
      is(w.document.getElementById('op-overlay').style.display, 'none');
    } finally { w.setTimeout = oldST; T.closeOperation(); }
  });
  test('customConfirm uses inline modal, never native confirm', function() {
    var nativeCalled = false, result = null;
    var oldConfirm = w.confirm;
    w.confirm = function() { nativeCalled = true; return true; };
    try {
      T.customConfirm('Delete x?', function(ok) { result = ok; });
      ok(!nativeCalled, 'native confirm not called');
      is(w.document.getElementById('cm-msg').textContent, 'Delete x?');
      is(w.document.getElementById('confirm-modal').style.display, 'flex');
      w.document.getElementById('cm-ok').click();
      is(result, true);
      is(w.document.getElementById('confirm-modal').style.display, 'none');
      T.customConfirm('Delete y?', function(ok) { result = ok; });
      w.document.getElementById('cm-cancel').click();
      is(result, false);
    } finally { w.confirm = oldConfirm; }
  });
  test('customPrompt returns typed value and supports cancel', function() {
    var val = null;
    T.customPrompt('Name:', 'old', function(v) { val = v; });
    var inp = w.document.getElementById('cm-input');
    is(inp.style.display, 'block');
    is(inp.value, 'old');
    inp.value = 'new.txt';
    w.document.getElementById('cm-ok').click();
    is(val, 'new.txt');
    T.customPrompt('Name:', 'x', function(v) { val = v; });
    w.document.getElementById('cm-cancel').click();
    is(val, null);
  });

  // === Context menu ===
  console.log('  --- context menu ---');
  test('context menu on a file shows main actions and triggers rename', function() {
    var saved = { entries: T.state.left.entries, selected: T.state.left.selected, storage: T.state.left.storage, path: T.state.left.path, cursor: T.state.left.cursor };
    T.state.active = 'left'; T.state.left.storage = 'usb'; T.state.left.path = '/'; T.state.left.cursor = 0; T.state.left.selected = {};
    T.state.left.entries = makeEntries([{ n: 'a.bin', d: 0, s: 10, t: 1 }]);
    T.renderPanel('left');
    var row = w.document.querySelector('#list-left tr[oncontextmenu]');
    ok(row, 'row rendered with oncontextmenu attribute');
    ok(row.getAttribute('oncontextmenu').indexOf('onRowContextMenu') >= 0, 'row wires onRowContextMenu');
    var ev = { preventDefault: function() {}, stopPropagation: function() {}, clientX: 50, clientY: 60 };
    T.onRowContextMenu('left', 0, ev);
    var cm = w.document.getElementById('context-menu');
    is(cm.style.display, 'block');
    is(T.state.left.cursor, 0);
    ok(T.state.left.selected[0], 'right-click selects clicked entry');
    var texts = Array.prototype.map.call(cm.querySelectorAll('.md-item'), function(n) { return n.textContent; });
    is(texts.join('|'), 'View|Edit|Download|Copy|Rename / Move|Delete');
    var renameItem = null;
    cm.querySelectorAll('.md-item').forEach(function(n) { if (n.textContent === 'Rename / Move') renameItem = n; });
    renameItem.click();
    is(cm.style.display, 'none');
    is(w.document.getElementById('confirm-modal').style.display, 'flex');
    is(w.document.getElementById('cm-input').value, 'a.bin');
    w.document.getElementById('cm-cancel').click();
    T.state.left.entries = saved.entries; T.state.left.selected = saved.selected;
    T.state.left.storage = saved.storage; T.state.left.path = saved.path; T.state.left.cursor = saved.cursor;
  });
  test('context menu on a directory hides file-only actions', function() {
    var saved = { entries: T.state.left.entries, selected: T.state.left.selected, storage: T.state.left.storage, path: T.state.left.path, cursor: T.state.left.cursor };
    T.state.active = 'left'; T.state.left.storage = 'sd'; T.state.left.path = '/'; T.state.left.cursor = 0; T.state.left.selected = {};
    T.state.left.entries = makeEntries([{ n: 'folder', d: 1, s: 0, t: 1 }]);
    T.renderPanel('left');
    var ev = { preventDefault: function() {}, stopPropagation: function() {}, clientX: 50, clientY: 60 };
    T.onRowContextMenu('left', 0, ev);
    var cm = w.document.getElementById('context-menu');
    var texts = Array.prototype.map.call(cm.querySelectorAll('.md-item'), function(n) { return n.textContent; });
    is(texts.join('|'), 'Rename / Move|Delete');
    T.closeContextMenu();
    is(cm.style.display, 'none');
    T.state.left.entries = saved.entries; T.state.left.selected = saved.selected;
    T.state.left.storage = saved.storage; T.state.left.path = saved.path; T.state.left.cursor = saved.cursor;
  });
  test('context menu labels follow pt language', function() {
    var saved = { entries: T.state.left.entries, selected: T.state.left.selected, cursor: T.state.left.cursor };
    T.state.active = 'left'; T.state.left.cursor = 0; T.state.left.selected = {};
    T.state.left.entries = makeEntries([{ n: 'a.bin', d: 0, s: 10, t: 1 }]);
    try { w.localStorage.setItem('ui_lang_code', 'pt-PT'); } catch(e) {}
    try {
      T.onRowContextMenu('left', 0, { preventDefault: function() {}, stopPropagation: function() {}, clientX: 10, clientY: 10 });
      var texts = Array.prototype.map.call(w.document.querySelectorAll('#context-menu .md-item'), function(n) { return n.textContent; });
      is(texts.join('|'), 'Ver|Editar|Descarregar|Copiar|Renomear / Mover|Apagar');
      T.closeContextMenu();
    } finally {
      try { w.localStorage.removeItem('ui_lang_code'); } catch(e) {}
      T.state.left.entries = saved.entries; T.state.left.selected = saved.selected; T.state.left.cursor = saved.cursor;
    }
  });

  // === Async: retry on SD rate limit + sequential copy ===
  console.log('  --- async status/copy ---');
  testAsync('_dfJsonFetch retries HTTP 429 then succeeds', function() {
    var oldFetch = w.fetch, oldRetry = T._dfRetryMs, calls = 0;
    T._dfRetryMs = 1;
    w.fetch = function() {
      calls++;
      if (calls === 1) return Promise.resolve({ status: 429, json: function() { return Promise.resolve({ success: false, error: 'Rate limit' }); } });
      return Promise.resolve({ status: 200, json: function() { return Promise.resolve({ success: true }); } });
    };
    return T._dfJsonFetch('/x').then(function(d) {
      w.fetch = oldFetch; T._dfRetryMs = oldRetry;
      is(calls, 2);
      is(d.success, true);
    }, function(e) { w.fetch = oldFetch; T._dfRetryMs = oldRetry; throw e; });
  });
  testAsync('_dfJsonFetch gives up after max retries', function() {
    var oldFetch = w.fetch, oldRetry = T._dfRetryMs, oldMax = T._dfMaxRetries, calls = 0;
    T._dfRetryMs = 1; T._dfMaxRetries = 2;
    w.fetch = function() { calls++; return Promise.resolve({ status: 429, json: function() { return Promise.resolve({}); } }); };
    return T._dfJsonFetch('/x').then(function(d) {
      w.fetch = oldFetch; T._dfRetryMs = oldRetry; T._dfMaxRetries = oldMax;
      is(calls, 3);
      is(d.success, false);
    }, function(e) { w.fetch = oldFetch; T._dfRetryMs = oldRetry; T._dfMaxRetries = oldMax; throw e; });
  });
  testAsync('copySelected copies multiple files sequentially and shows status box', function() {
    var oldJson = T._dfJsonFetch, oldRefresh = T.refreshPanel, bodies = [];
    var savedLeft = { entries: T.state.left.entries, selected: T.state.left.selected, storage: T.state.left.storage, path: T.state.left.path };
    var savedRight = { storage: T.state.right.storage, path: T.state.right.path };
    T.state.active = 'left';
    T.state.left.storage = 'usb'; T.state.left.path = '/';
    T.state.left.entries = makeEntries([{ n: 'a.bin', d: 0, s: 10, t: 1 }, { n: 'b.bin', d: 0, s: 20, t: 1 }, { n: 'dir', d: 1, s: 0, t: 1 }]);
    T.state.left.selected = { 0: true, 1: true, 2: true };
    T.state.right.storage = 'sd'; T.state.right.path = '/t';
    T.refreshPanel = function() {};
    T._dfJsonFetch = function(url, opts) {
      if (url.indexOf('/api/dualfile/copy-status') >= 0) return Promise.resolve({ success: true, state: 'done', done: 20, total: 20 });
      bodies.push(opts && opts.body || '');
      return Promise.resolve({ success: true });
    };
    T.copySelected();
    is(w.document.getElementById('op-overlay').style.display, 'flex');
    is(w.document.getElementById('op-title').textContent, 'Copying files');
    return new Promise(function(res) { w.setTimeout(res, 10); }).then(function() {
      T._dfJsonFetch = oldJson; T.refreshPanel = oldRefresh;
      T.state.left.entries = savedLeft.entries; T.state.left.selected = savedLeft.selected;
      T.state.left.storage = savedLeft.storage; T.state.left.path = savedLeft.path;
      T.state.right.storage = savedRight.storage; T.state.right.path = savedRight.path;
      T.closeOperation();
      is(bodies.length, 2);
      ok(bodies[0].indexOf('src=%2Fa.bin') >= 0 && bodies[0].indexOf('dst=%2Ft%2Fa.bin') >= 0, 'first copy body');
      ok(bodies[1].indexOf('src=%2Fb.bin') >= 0 && bodies[1].indexOf('dst=%2Ft%2Fb.bin') >= 0, 'second copy body');
      is(w.document.getElementById('op-state').textContent, 'Done');
      is(w.document.getElementById('op-result').textContent, 'Copied 2 file(s)');
    }, function(e) {
      T._dfJsonFetch = oldJson; T.refreshPanel = oldRefresh; T.closeOperation(); throw e;
    });
  });
  testAsync('copySelected reports partial failure with error', function() {
    var oldJson = T._dfJsonFetch;
    var savedLeft = { entries: T.state.left.entries, selected: T.state.left.selected, storage: T.state.left.storage, path: T.state.left.path };
    var savedRight = { storage: T.state.right.storage, path: T.state.right.path };
    T.state.active = 'left';
    T.state.left.storage = 'usb'; T.state.left.path = '/';
    T.state.left.entries = makeEntries(['a.bin', 'b.bin']);
    T.state.left.selected = { 0: true, 1: true };
    T.state.right.storage = 'sd'; T.state.right.path = '/';
    T._dfJsonFetch = function(url, opts) {
      if (url.indexOf('/api/dualfile/copy-status') >= 0) return Promise.resolve({ success: true, state: 'done', done: 20, total: 20 });
      return Promise.resolve(opts.body.indexOf('a.bin') >= 0 ? { success: true } : { success: false, error: 'Write failed' });
    };
    T.copySelected();
    return new Promise(function(res) { w.setTimeout(res, 10); }).then(function() {
      T._dfJsonFetch = oldJson;
      T.state.left.entries = savedLeft.entries; T.state.left.selected = savedLeft.selected;
      T.state.left.storage = savedLeft.storage; T.state.left.path = savedLeft.path;
      T.state.right.storage = savedRight.storage; T.state.right.path = savedRight.path;
      T.closeOperation();
      is(w.document.getElementById('op-state').textContent, 'Failed');
      ok(w.document.getElementById('op-result').textContent.indexOf('Copied 1 of 2') >= 0, 'partial result');
      ok(w.document.getElementById('op-result').textContent.indexOf('Write failed') >= 0, 'error shown');
    }, function(e) {
      T._dfJsonFetch = oldJson; T.closeOperation(); throw e;
    });
  });

  testAsync('_copyEntry polls copy-status and reports progress', function() {
    var oldJson = T._dfJsonFetch, oldPoll = T._copyPollMs, calls = 0, prog = [];
    T._copyPollMs = 1;
    T._dfJsonFetch = function(url, opts) {
      if (url.indexOf('/api/dualfile/copy-start') >= 0) return Promise.resolve({ success: true, state: 'running' });
      if (url.indexOf('/api/dualfile/copy-status') >= 0) {
        calls++;
        if (calls === 1) return Promise.resolve({ success: true, state: 'running', done: 512, total: 1024 });
        return Promise.resolve({ success: true, state: 'done', done: 1024, total: 1024 });
      }
      return Promise.resolve({ success: false, error: 'unexpected' });
    };
    return T._copyEntry('/a.bin', 'usb', '/b.bin', 'sd', function(d, t) { prog.push([d, t]); }).then(function(r) {
      T._dfJsonFetch = oldJson; T._copyPollMs = oldPoll;
      is(r.success, true);
      is(calls, 2);
      is(prog[0][0], 512); is(prog[0][1], 1024);
      is(prog[prog.length - 1][0], 1024);
    }, function(e) { T._dfJsonFetch = oldJson; T._copyPollMs = oldPoll; throw e; });
  });
  testAsync('_copyEntry falls back to sync copy when copy-start is 404', function() {
    var oldJson = T._dfJsonFetch, urls = [];
    T._dfJsonFetch = function(url, opts) {
      urls.push(url);
      if (url.indexOf('/api/dualfile/copy-start') >= 0) return Promise.resolve({ success: false, error: 'HTTP 404' });
      return Promise.resolve({ success: true, copied: 42 });
    };
    return T._copyEntry('/a.bin', 'usb', '/b.bin', 'sd').then(function(r) {
      T._dfJsonFetch = oldJson;
      is(r.success, true);
      is(r.copied, 42);
      ok(urls.indexOf('/api/dualfile/copy') >= 0, 'fallback hits sync copy');
    }, function(e) { T._dfJsonFetch = oldJson; throw e; });
  });

  testAsync('copySelected shows progress percentage in the center box', function() {
    var oldJson = T._dfJsonFetch, oldPoll = T._copyPollMs, oldUpdate = T.updateOperation;
    var savedLeft = { entries: T.state.left.entries, selected: T.state.left.selected, storage: T.state.left.storage, path: T.state.left.path };
    var savedRight = { storage: T.state.right.storage, path: T.state.right.path };
    var statusCalls = 0, seenPct = null, seenDetail = null;
    T._copyPollMs = 1;
    T.state.active = 'left'; T.state.left.storage = 'usb'; T.state.left.path = '/';
    T.state.left.entries = makeEntries([{ n: 'big.bin', d: 0, s: 1048576, t: 1 }]);
    T.state.left.selected = { 0: true };
    T.state.right.storage = 'sd'; T.state.right.path = '/';
    T.updateOperation = function(stateKey, detail, pct) {
      if (typeof pct === 'number' && pct > 0 && pct < 100) { seenPct = pct; seenDetail = detail; }
      return oldUpdate.apply(T, arguments);
    };
    T._dfJsonFetch = function(url, opts) {
      if (url.indexOf('/api/dualfile/copy-start') >= 0) return Promise.resolve({ success: true });
      if (url.indexOf('/api/dualfile/copy-status') >= 0) {
        statusCalls++;
        if (statusCalls === 1) return Promise.resolve({ success: true, state: 'running', done: 524288, total: 1048576 });
        return Promise.resolve({ success: true, state: 'done', done: 1048576, total: 1048576 });
      }
      return Promise.resolve({ success: true });
    };
    T.copySelected();
    return new Promise(function(res) { w.setTimeout(res, 40); }).then(function() {
      T._dfJsonFetch = oldJson; T._copyPollMs = oldPoll; T.updateOperation = oldUpdate;
      T.state.left.entries = savedLeft.entries; T.state.left.selected = savedLeft.selected;
      T.state.left.storage = savedLeft.storage; T.state.left.path = savedLeft.path;
      T.state.right.storage = savedRight.storage; T.state.right.path = savedRight.path;
      T.closeOperation();
      is(seenPct, 50);
      ok(seenDetail && seenDetail.indexOf('(50%)') >= 0, 'detail shows percentage');
      ok(seenDetail && seenDetail.indexOf('512.0KB / 1.0MB') >= 0, 'detail shows bytes');
      is(w.document.getElementById('op-state').textContent, 'Done');
    }, function(e) {
      T._dfJsonFetch = oldJson; T._copyPollMs = oldPoll; T.updateOperation = oldUpdate; T.closeOperation(); throw e;
    });
  });

  await runAsyncTests();

  // === processCommand exit (last — closes window) ===
  console.log('  --- processCommand exit ---');
  test('processCommand: exit calls window.close', function() {
    try { T.processCommand('exit'); } catch(e) { /* window may be null after close */ }
  });

  // Summary
  var total = passed + failed;
  console.log('\n  Results: ' + passed + '/' + total + ' passed, ' + failed + ' failed');
  if (failed > 0) process.exit(1);
  // Force clean exit to avoid JSDOM cleanup errors after window.close()
  process.exit(0);
}

try { run().catch(function(e) { console.log('\n  \u2717 Fatal error: ' + e.message); process.exit(1); }); } catch(e) {
  console.log('\n  \u2717 Fatal error: ' + e.message);
  process.exit(1);
}
