// /sensor-charts — an own-source series (S7, Omron) must read its values from the day JSON.
//
// Regression: getData() had a branch per source but no fallback, so `s7_7_word_0` and
// `omron_9_dm100` returned [] while the API delivered 41 points: the chart drew an empty
// legend ("word_0 ()") and MIN/MAX/AVG stayed "--".
const fs = require('fs');
const path = require('path');

const ASSET = path.join(__dirname, '..', '..', 'chatgpt', 'src', 'webpages', 'assets',
                        'page_sensor_charts_asset.h');

var passed = 0, failed = 0;
function test(name, fn) {
  try { fn(); passed++; console.log('  \u2713 ' + name); }
  catch (e) { failed++; console.log('  \u2717 ' + name + ': ' + e.message); }
}
function eq(a, b, m) {
  const A = JSON.stringify(a), B = JSON.stringify(b);
  if (A !== B) throw new Error((m || 'mismatch') + ': ' + A + ' != ' + B);
}

// Pull getData() out of the page asset and evaluate it with the helpers it calls.
function getDataFn() {
  const src = fs.readFileSync(ASSET, 'utf8');
  const i = src.indexOf('function getData(key,d){');
  if (i < 0) throw new Error('getData not found');
  let depth = 0, end = -1;
  for (let k = src.indexOf('{', i); k < src.length; k++) {
    if (src[k] === '{') depth++;
    else if (src[k] === '}') { depth--; if (depth === 0) { end = k + 1; break; } }
  }
  if (end < 0) throw new Error('getData not closed');
  const body = src.slice(i, end);
  const factory = new Function('calcDew', 'calcHeat', 'calcAlt', 'seaLvl',
    body + '; return getData;');
  return factory(() => 0, () => 0, () => 0, 0);
}

const getData = getDataFn();
const day = {
  labels: ['00:03', '00:33'],
  timestamps: [1, 2],
  s7_7_word_0: [4660.0, 4660.0],
  s7_7_word_1: [22136.0, 22136.0],
  omron_9_dm100: [200.0, 201.0],
  omron_9_dm101: [],
  mb_1_temp: [21.5, 22.0],
  rs232_col1: [9, 10],
  prox_ch1_in: [3, 4],
  extra_0: [7, 8],
  temperature: [20, 21], humidity: [40, 41], pressure: [1000, 1001]
};

test('s7: a word series reads its own array', () =>
  eq(getData('s7_7_word_0', day), [4660.0, 4660.0]));
test('omron: a DM series reads its own array', () =>
  eq(getData('omron_9_dm100', day), [200.0, 201.0]));
test('omron: an empty series stays empty (no invented points)', () =>
  eq(getData('omron_9_dm101', day), []));
test('modbus / rs232 / proximity / extra keep their branches', () => {
  eq(getData('mb_1_temp', day), [21.5, 22.0]);
  eq(getData('rs232_col1', day), [9, 10]);
  eq(getData('prox_ch1_in', day), [3, 4]);
  eq(getData('extra_0', day), [7, 8]);
});
test('sensor keys keep their own mapping', () => {
  eq(getData('temp', day), [20, 21]);
  eq(getData('humidity', day), [40, 41]);
});
test('an unknown key returns an empty array, never undefined', () =>
  eq(getData('nope_missing', day), []));

console.log('\nResults: ' + passed + '/' + (passed + failed) + ' passed, ' + failed + ' failed');
process.exit(failed === 0 ? 0 : 1);
