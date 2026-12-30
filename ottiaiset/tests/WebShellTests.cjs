const { readFileSync } = require('node:fs');
const { join } = require('node:path');
const { runInNewContext } = require('node:vm');
const { test } = require('node:test');
const assert = require('node:assert/strict');

const html = readFileSync(join(__dirname, '../web/shell.html'), 'utf8');
const code = html.match(/<script>([\s\S]*?)<\/script>/)[1];

async function startup({ secure = true, gpu } = {}) {
  const classes = new Set();
  const status = { textContent: '', classList: { add: (name) => classes.add(name) } };
  const canvas = { addEventListener() {}, focus() {} };
  const source = { attributes: [{ name: 'src', value: 'ottiaiset.js' }], textContent: '' };
  const listeners = {};
  const loaded = [];
  const context = {
    document: {
      getElementById: (id) => ({ status, canvas, 'game-script': { content: { querySelector: () => source } } })[id],
      createElement: () => ({ setAttribute(name, value) { this[name] = value; } }),
      body: { appendChild: (script) => loaded.push(script) },
    },
    navigator: { gpu },
    window: { isSecureContext: secure, addEventListener: (name, fn) => { listeners[name] = fn; } },
    location: { search: '?2d&seed=123' }, URLSearchParams,
    console: { log() {}, warn() {}, error() {} },
  };
  await runInNewContext(code, context);
  return { status, classes, loaded, listeners, module: context.Module };
}

test('insecure context does not load the aquarium', async () => {
  const result = await startup({ secure: false, gpu: { requestAdapter: () => assert.fail() } });
  assert.match(result.status.textContent, /HTTPS/);
  assert.equal(result.loaded.length, 0);
});

test('missing WebGPU API gives a persistent explanation', async () => {
  const result = await startup();
  assert.match(result.status.textContent, /WebGPU is not available/);
  assert.equal(result.loaded.length, 0);
  result.module.setStatus('Running...');
  result.module.setStatus('');
  assert.match(result.status.textContent, /WebGPU is not available/);
});

test('no supported adapter stops loading', async () => {
  const result = await startup({ gpu: { requestAdapter: async () => null } });
  assert.match(result.status.textContent, /WebGPU-compatible graphics adapter/);
  assert.equal(result.loaded.length, 0);
});

test('rejected adapter request shows an error', async () => {
  const result = await startup({ gpu: { requestAdapter: async () => { throw Error('unavailable'); } } });
  assert.equal(result.loaded.length, 0);
  assert.ok(result.classes.has('error'));
});

test('supported adapter loads the generated script once and preserves arguments', async () => {
  const result = await startup({ gpu: { requestAdapter: async () => ({}) } });
  assert.equal(result.loaded.length, 1);
  assert.equal(result.loaded[0].src, 'ottiaiset.js');
  assert.deepEqual(Array.from(result.module.arguments), ['--2d', '--seed', '123']);
  result.module.setStatus('');
  assert.equal(result.status.textContent, '');
  result.module.reportStartupError();
  assert.match(result.status.textContent, /Failed to initialize/);
  result.module.setStatus('');
  assert.match(result.status.textContent, /Failed to initialize/);
});

test('script load failure and runtime abort give persistent errors', async () => {
  for (const fail of [r => r.loaded[0].onerror(), r => r.module.onAbort('abort')]) {
    const result = await startup({ gpu: { requestAdapter: async () => ({}) } });
    fail(result);
    assert.ok(result.classes.has('error'));
    const message = result.status.textContent;
    result.module.setStatus('');
    assert.equal(result.status.textContent, message);
  }
});

test('device loss is explained and validation logs do not block controls', async () => {
  const result = await startup({ gpu: { requestAdapter: async () => ({}) } });
  result.module.setStatus('');
  result.module.printErr('WebGPU uncaptured error!');
  assert.equal(result.status.textContent, '');
  result.module.printErr('WebGPU device has been lost.');
  assert.match(result.status.textContent, /graphics device was lost/);
  assert.ok(result.classes.has('error'));
});
