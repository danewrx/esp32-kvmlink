const { test } = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
require('../../firmware/web/js/docs/docs-core.js');
const core = globalThis.ApiExplorer;
const spec = JSON.parse(fs.readFileSync(path.join(__dirname, '../../api/openapi.json'), 'utf8'));
const operations = core.operations(spec);
const find = (method, route) => operations.find((operation) => operation.method === method && operation.path === route);

test('discovers every operation and resolves nested references', () => {
  assert.equal(operations.length, Object.values(spec.paths).reduce((count, item) => count + Object.keys(item).length, 0));
  assert.equal(core.resolve(spec, { $ref: '#/components/schemas/Key' }).type, 'object');
  assert.throws(() => core.resolve(spec, { $ref: 'https://example.com/schema' }));
  for (const operation of operations) {
    for (const response of Object.values(operation.responses)) {
      const schema = core.resolve(spec, response).content?.['application/json']?.schema;
      if (schema) {
        assert.doesNotThrow(() => JSON.stringify(core.example(spec, schema)));
        assert.ok(core.schemaRows(spec, schema).length);
      }
    }
  }
});

test('shows public, optional, session-only and key-compatible access correctly', () => {
  assert.equal(core.authLabel(find('GET', '/health')), 'Public');
  const anonymous = { ...find('GET', '/health'), security: [{}] };
  assert.equal(core.authLabel(anonymous), 'Public');
  assert.equal(core.buildRequest(anonymous, {}, 'unused').headers.Authorization, undefined);
  assert.equal(core.authLabel(find('GET', '/actions')), 'Token optional');
  assert.equal(core.authLabel(find('POST', '/api/password')), 'Session token');
  assert.equal(core.authLabel(find('POST', '/api/keys')), 'Administrator session');
  assert.equal(core.authLabel(find('POST', '/action/{id}')), 'Session or API key');
});

test('renders numeric limits and zero defaults without confusing bytes and characters', () => {
  assert.deepEqual(core.constraints(spec, { type: 'integer', minimum: 0, maximum: 3650, default: 0 }), ['Value: 0–3650.', 'Default: 0.']);
  const name = find('POST', '/api/keys').fields.find((field) => field.name === 'name');
  const rules = core.constraints(spec, name.schema);
  assert.ok(rules.includes('Length: 1–32 characters.'));
  assert.ok(rules.includes('UTF-8 length: at most 64 bytes.'));
  const password = find('POST', '/api/password').fields.find((field) => field.name === 'new_password');
  assert.ok(core.constraints(spec, password.schema).includes('UTF-8 length: 8–128 bytes.'));
  assert.ok(!core.constraints(spec, password.schema).some((rule) => rule.includes('characters')));
});

test('exposes conditional setup fields and operation requirements', () => {
  const setup = find('POST', '/setup/api/validate');
  assert.ok(setup.fields.find((field) => field.name === 'account_password').schema['x-required-when'].includes('step is account'));
  assert.ok(setup.requirements.some((rule) => rule.includes('step=wifi')));
  assert.ok(setup.requirements.some((rule) => rule.includes('Closed setup returns 404')));
  assert.ok(setup.bodySchema.allOf.length);
  const wifi = setup.fields.find((field) => field.name === 'password');
  assert.ok(core.constraints(spec, wifi.schema).some((rule) => rule.includes('Must equal "".') && rule.includes('8–63 bytes')));
});

test('sends the setup code in a dedicated header and redacts it from copied commands', () => {
  const save = find('POST', '/setup/api/save');
  const code = '000000000000000000000000';
  const values = { 'header:X-KVMLink-Setup-Code': code };
  const request = core.buildRequest(save, values, 'unused');
  assert.equal(core.authLabel(save), 'Setup network');
  assert.equal(request.headers['X-KVMLink-Setup-Code'], code);
  assert.equal(request.headers.Authorization, undefined);
  assert.ok(!request.path.includes(code));
  assert.ok(!request.body.includes(code));
  const command = core.curl(save, values, 'http://192.168.4.1');
  assert.ok(command.includes('X-KVMLink-Setup-Code: YOUR_PASSWORD'));
  assert.ok(!command.includes(code));
});

test('renders nested manifest limits, alternatives, reserved bits and constants', () => {
  const manifest = find('POST', '/api/kvm/import').fields.find((field) => field.name === 'manifest');
  const rows = core.schemaRows(spec, manifest.schema.contentSchema);
  const row = (name) => rows.find((item) => item.name === name);
  assert.ok(row('hotkeys.holdMs').description.includes('Value: 1–250.'));
  assert.ok(row('actions').description.includes('Items: 1–62.'));
  assert.equal(row('actions[].prefix').type, 'integer');
  assert.ok(row('actions[].prefix').description.includes('Value: 4–115. OR Value: 224–231.'));
  assert.ok(row('actions[].scopeBit').description.includes('Must not equal 18.'));
  assert.ok(row('schemaVersion').description.includes('Must equal 1.'));
  assert.equal(core.example(spec, { const: '' }), '');
});

test('encodes paths, queries and form bodies without changing user values', () => {
  const action = core.buildRequest(find('POST', '/action/{id}'), { 'path:id': '../pc1?x=1#' }, 'example-token');
  assert.equal(action.path, '/action/..%2Fpc1%3Fx%3D1%23');
  assert.equal(action.headers.Authorization, 'Bearer example-token');
  assert.equal(action.body, undefined);
  assert.equal(core.buildRequest(find('GET', '/log'), { 'query:limit': '10' }).path, '/log?limit=10');
  const login = core.buildRequest(find('POST', '/api/login'), { 'body:username': 'a+b & c', 'body:password': 'x=y?' }, 'unused');
  assert.equal(login.headers.Authorization, undefined);
  assert.equal(login.headers['Content-Type'], 'application/x-www-form-urlencoded');
  assert.deepEqual(Object.fromEntries(new URLSearchParams(login.body)), { username: 'a+b & c', password: 'x=y?' });
});

test('omits optional blank fields while leaving body validation to the API', () => {
  const request = core.buildRequest(find('POST', '/api/keys'), { 'body:name': '', 'body:scopes': 'actions', 'body:kvm': '', 'body:expires_in_days': '' });
  assert.equal(request.body, 'name=&scopes=actions');
  assert.throws(() => core.buildRequest(find('POST', '/action/{id}'), {}), /Enter a value for id/);
  assert.throws(() => core.buildRequest({ path: '//example.com', fields: [], security: [], method: 'GET' }, {}), /Invalid API path/);
});

test('cURL examples never include entered tokens or password values', () => {
  const command = core.curl(find('POST', '/api/password'), { 'body:current_password': 'private-current', 'body:new_password': 'private-new' }, 'http://device.local');
  assert.ok(command.includes('Bearer YOUR_TOKEN'));
  assert.ok(command.includes('YOUR_PASSWORD'));
  assert.ok(!command.includes('private-current'));
  assert.ok(!command.includes('private-new'));
  const login = core.curl(find('POST', '/api/login'), { 'body:username': "name'quoted", 'body:password': 'private-password' }, 'http://device.local');
  assert.ok(!login.includes('private-password'));
  assert.ok(!login.includes('Authorization'));
  assert.ok(login.includes('name%27quoted'));
});

test('sends credentials only through the explicit bearer header and preserves error responses', async () => {
  const controller = new AbortController();
  const request = core.buildRequest(find('GET', '/api/session'), {}, 'example-token');
  let sent;
  const response = await core.send(request, { signal: controller.signal, fetcher: async (url, options) => {
    sent = { url, options };
    return { ok: false, status: 401, text: async () => '{"error":"unauthorised","message":"Sign in"}', headers: new Map([['content-type', 'application/json']]) };
  } });
  assert.equal(sent.url, '/api/session');
  assert.equal(sent.options.credentials, 'omit');
  assert.equal(sent.options.redirect, 'error');
  assert.equal(sent.options.cache, 'no-store');
  assert.equal(sent.options.signal, controller.signal);
  assert.equal(sent.options.headers.Authorization, 'Bearer example-token');
  assert.equal(response.status, 401);
  assert.equal(response.ok, false);
  assert.equal(JSON.parse(response.body).message, 'Sign in');
  assert.equal(response.headers, 'content-type: application/json');
});

test('handles empty and text responses and propagates cancellation or network failures', async () => {
  const request = core.buildRequest(find('GET', '/health'), {});
  const empty = await core.send(request, { fetcher: async () => ({ ok: true, status: 204, text: async () => '', headers: new Map() }) });
  assert.equal(empty.body, 'No response body.');
  const text = await core.send(request, { fetcher: async () => ({ ok: false, status: 502, text: async () => '<h1>Offline</h1>', headers: new Map() }) });
  assert.equal(text.body, '<h1>Offline</h1>');
  const controller = new AbortController();
  const running = core.send(request, { signal: controller.signal, fetcher: (_url, options) => new Promise((_resolve, reject) => options.signal.addEventListener('abort', () => reject(options.signal.reason))) });
  controller.abort();
  await assert.rejects(running, { name: 'AbortError' });
  await assert.rejects(core.send(request, { fetcher: async () => { throw new Error('Offline'); } }), /Offline/);
});
