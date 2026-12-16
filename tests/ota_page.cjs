const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const { test } = require('node:test');

const source = fs.readFileSync(path.join(__dirname, '..', 'air_web.h'), 'utf8');
const scripts = Array.from(source.matchAll(/<script>([\s\S]*?)<\/script>/g));
const script = scripts.find(m => m[1].includes("xhr.open('POST','/update')"))[1];

function page(sequence) {
  const form = { addEventListener(_, cb) { this.submit = cb; } };
  const controls = { form, input: { files: [{ name: 'firmware.ota.bin', size: 4096 }] },
    button: {}, progress: {}, '[role=status]': {} };
  const state = { path: null, req: null, polls: 0, timer: [] };
  class Xhr {
    constructor() { this.upload = {}; state.req = this; }
    open(method, route) { assert.equal(method, 'POST'); assert.equal(route, '/update'); }
    send(data) { assert.equal(data.name, 'update'); }
  }
  vm.runInNewContext(script, {
    document: { querySelector: name => controls[name] },
    confirm: () => true,
    fetch: async () => { const value = sequence[state.polls++]; if (!value) throw Error('offline');
      return { ok: true, text: async () => value }; },
    AbortSignal, XMLHttpRequest: Xhr,
    FormData: class { append(name) { this.name = name; } },
    setTimeout: cb => state.timer.push(cb),
    location: { replace(v) { state.path = v; } },
    Date,
  });
  return { ...controls, state };
}

test('does not reload when ESPHome returns HTTP 200 but rejects the update', async () => {
  const p = page(['boot-a']);
  await p.form.submit({ preventDefault() {} });
  Object.assign(p.state.req, { status: 200, responseText: 'Update Failed!' });
  p.state.req.onload();
  assert.match(p['[role=status]'].textContent, /未接受/);
  assert.equal(p.button.disabled, false);
  assert.equal(p.state.timer.length, 0);
});

test('returns to the dashboard only after a new boot ID', async () => {
  const p = page(['boot-a', 'boot-a', null, 'boot-b']);
  await p.form.submit({ preventDefault() {} });
  Object.assign(p.state.req, { status: 200, responseText: 'Update Successful!' });
  p.state.req.onload();
  for(let i=0;i<3;i++){
    assert.equal(p.state.path, null);
    p.state.timer.shift()();
    await new Promise(r=>setImmediate(r));
  }
  assert.equal(p.state.path, '/');
});
