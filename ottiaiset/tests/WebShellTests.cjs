const { readFileSync } = require('node:fs');
const { join } = require('node:path');
const { runInNewContext } = require('node:vm');
const { test } = require('node:test');
const assert = require('node:assert/strict');

const html = readFileSync(join(__dirname, '../web/shell.html'), 'utf8');
const code = html.match(/<script>([\s\S]*?)<\/script>/)[1];

async function startup({ secure = true, gpu, storage } = {}) {
  const classes = new Set();
  const status = { textContent: '', classList: { add: (name) => classes.add(name) } };
  let focused = null;
  const canvas = { addEventListener() {}, focus() { focused = 'canvas'; } };
  const source = { attributes: [{ name: 'src', value: 'ottiaiset.js' }], textContent: '' };
  const listeners = {};
  const nameEvents = {};
  const nameDialog = { open: false, showModal() { this.open = true; }, close() { this.open = false; },
    addEventListener: (name, fn) => { nameEvents[name] = fn; } };
  const nameInput = { value: '', focus() { focused = 'name'; }, select() {} };
  const nameError = { textContent: '' };
  const nameForm = { addEventListener: (name, fn) => { nameEvents[name] = fn; } };
  const nameCancel = { addEventListener: (name, fn) => { nameEvents[name] = fn; } };
  const loaded = [];
  const context = {
    document: {
      getElementById: (id) => ({ status, canvas, 'specimen-name-dialog': nameDialog, 'specimen-name': nameInput, 'specimen-name-error': nameError, 'specimen-name-form':nameForm, 'specimen-name-cancel':nameCancel, 'game-script': { content: { querySelector: () => source } } })[id],
      createElement: () => ({ setAttribute(name, value) { this[name] = value; } }),
      body: { appendChild: (script) => loaded.push(script) },
    },
    navigator: { gpu },
    window: { localStorage: storage, isSecureContext: secure, addEventListener: (name, fn) => { listeners[name] = fn; } },
    location: { search: '?2d&seed=123' }, URLSearchParams,
    console: { log() {}, warn() {}, error() {} },
  };
  await runInNewContext(code, context);
  return { status, classes, loaded, listeners, nameEvents, nameDialog, nameInput, nameError, focused: () => focused, module: context.Module };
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

test('terrarium storage survives a new shell instance', async () => {
  const values = new Map();
  const storage = { getItem: key => values.get(key) ?? null, setItem: (key, value) => values.set(key, value) };
  const gpu = { requestAdapter: async () => ({}) };
  const first = await startup({ gpu, storage });
  assert.equal(first.module.readTerrarium(), undefined);
  const save = 'OTTIAISET_TERRARIUM 2\n0 1\n';
  assert.equal(first.module.writeTerrarium(save), true);
  const reopened = await startup({ gpu, storage });
  assert.equal(reopened.module.readTerrarium(), save);
  assert.equal(reopened.module.writeTerrarium('x'.repeat(262145)), false);
  assert.equal(reopened.module.readTerrarium(), save);
});
test('storage denial or quota failure does not stop the shell', async () => {
  const storage = { getItem() { throw Error('denied'); }, setItem() { throw Error('quota'); } };
  const result = await startup({ gpu: { requestAdapter: async () => ({}) }, storage });
  assert.equal(result.module.readTerrarium(), null);
  assert.equal(result.module.writeTerrarium('save'), false);
  assert.equal(result.module.backupTerrarium(1, 'save'), false);
  assert.equal(result.loaded.length, 1);
  assert.ok(!result.classes.has('error'));
});

test('stable save key, legacy lookup and non-destructive migration backups', async () => {
  const values = new Map([['ottiaiset.terrarium.v1', 'legacy']]);
  const storage = { getItem: key => values.get(key) ?? null, setItem: (key, value) => values.set(key, value) };
  const result = await startup({ gpu: { requestAdapter: async () => ({}) }, storage });
  const m = result.module;
  assert.equal(m.readTerrarium(), undefined);
  assert.equal(m.readLegacyTerrarium(), 'legacy');
  assert.equal(m.backupTerrarium(1, 'old A'), true);
  assert.equal(m.backupTerrarium(1, 'old B'), true);
  assert.equal(m.backupTerrarium(1, 'old A'), true);
  assert.equal(values.get('ottiaiset.terrarium.backup.v1'), 'old A');
  assert.equal(values.get('ottiaiset.terrarium.backup.v1.1'), 'old B');
  assert.equal(m.writeTerrarium('migrated'), true);
  assert.equal(m.readTerrarium(), 'migrated');
  assert.equal(m.readLegacyTerrarium(), 'legacy');
});

test('V5 lighting save survives reload while preserving V4 backup', async () => {
  const values = new Map();
  const storage = { getItem: key => values.get(key) ?? null, setItem: (key, value) => values.set(key, value) };
  const gpu = { requestAdapter: async () => ({}) };
  const v4 = 'OTTIAISET_TERRARIUM 4\n0 1\n';
  const v5 = 'OTTIAISET_TERRARIUM 5\n0 1\nLIGHTS 4 0 0 4 3 2 1\n';
  const first = await startup({ gpu, storage });
  assert.equal(first.module.writeTerrarium(v4), true);
  assert.equal(first.module.backupTerrarium(4, v4), true);
  assert.equal(first.module.writeTerrarium(v5), true);
  const reopened = await startup({ gpu, storage });
  assert.equal(reopened.module.readTerrarium(), v5);
  assert.equal(values.get('ottiaiset.terrarium.backup.v4'), v4);
});
test('specimen name editor supports Finnish, validation, cancel and empty names', async () => {
  const r = await startup({ gpu: { requestAdapter: async () => ({}) } });
  const m = r.module, event = { preventDefault() {} };
  assert.equal(m.beginSpecimenName('Pierumato'), true);
  assert.equal(r.nameDialog.open, true);
  assert.equal(r.nameInput.value, 'Pierumato');
  assert.equal(m.takeSpecimenName(), undefined);
  r.nameInput.value = 'Bad 🐛';
  r.nameEvents.submit(event);
  assert.equal(r.nameDialog.open, true);
  assert.match(r.nameError.textContent, /Latin/);
  r.nameInput.value = 'Öttiäinen';
  r.nameEvents.submit(event);
  assert.equal(r.nameDialog.open, false);
  assert.equal(m.takeSpecimenName(), 'Öttiäinen');
  assert.equal(m.takeSpecimenName(), undefined);
  m.beginSpecimenName('A'); r.nameEvents.cancel(event);
  assert.equal(m.takeSpecimenName(), null);
  m.beginSpecimenName('A'); r.nameInput.value = ''; r.nameEvents.submit(event);
  assert.equal(m.takeSpecimenName(), '');
});

test('name dialog isolates keyboard events from SDL without canceling browser editing', async () => {
  const r = await startup({ gpu: { requestAdapter: async () => ({}) } });
  const m = r.module;
  m.onRuntimeInitialized();
  assert.equal(r.focused(), 'canvas');
  m.beginSpecimenName('Pierumato');
  assert.equal(r.focused(), 'name');
  for (const type of ['keydown', 'keypress', 'keyup']) {
    for (const key of ['ö', 'Backspace', 'Tab', 'ArrowLeft', 'Enter', 'Escape', 'v']) {
      let stopped = false;
      r.nameEvents[type]({ key, ctrlKey: key === 'v',
        stopPropagation() { stopped = true; },
        preventDefault() { assert.fail('native keyboard editing must remain available'); } });
      assert.equal(stopped, true, `${type} ${key} must not reach SDL`);
    }
  }
  r.nameInput.value = 'Plörösuikkeli';
  r.nameEvents.submit({ preventDefault() {} });
  assert.equal(m.takeSpecimenName(), 'Plörösuikkeli');
  assert.equal(r.focused(), 'canvas');
  m.beginSpecimenName('Plörösuikkeli');
  r.nameEvents.cancel({ preventDefault() {} });
  assert.equal(m.takeSpecimenName(), null);
  assert.equal(r.focused(), 'canvas');
});
