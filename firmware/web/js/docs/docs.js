(async () => {
  const $ = (id) => document.getElementById(id);
  const clone = (id) => $(id).content.firstElementChild.cloneNode(true);
  const core = window.ApiExplorer;
  const status = $('docs-status');
  let token = '';
  let activeRequest;

  try {
    const [project, response] = await Promise.all([window.projectReady, fetch('/openapi.json', { signal: AbortSignal.timeout(15000) })]);
    if (!response.ok) throw new Error('OpenAPI definition unavailable');
    const spec = await response.json();
    const operations = core.operations(spec);
    const cards = new Map();
    const categoryButtons = new Map();
    const categories = ['All endpoints', ...new Set(operations.map((operation) => operation.category))];
    let selectedCategory = categories[0];
    document.title = project.name + ' API documentation';
    $('docs-title').textContent = project.name + ' API';
    $('docs-description').textContent = spec.info.description.split('\n\n')[0];
    $('docs-guide-text').textContent = spec.info.description;

    const filter = () => {
      const query = $('docs-search').value.trim().toLocaleLowerCase();
      let count = 0;
      operations.forEach((operation) => {
        const card = cards.get(operation.operationId);
        const text = [operation.method, operation.path, operation.summary, operation.description, operation.category].join(' ').toLocaleLowerCase();
        card.hidden = !(selectedCategory === categories[0] || operation.category === selectedCategory) || !text.includes(query);
        if (!card.hidden) count++;
      });
      categoryButtons.forEach((button, name) => button.setAttribute('aria-pressed', String(name === selectedCategory)));
      $('docs-category').value = selectedCategory;
      $('docs-count').textContent = count + ' of ' + operations.length + ' endpoints';
      $('docs-empty').hidden = count !== 0;
    };
    categories.forEach((category, index) => {
      const item = clone('tpl-doc-category');
      item.querySelector('[data-name]').textContent = category;
      item.querySelector('[data-count]').textContent = index === 0 ? operations.length : operations.filter((operation) => operation.category === category).length;
      const button = item.querySelector('button');
      button.addEventListener('click', () => { selectedCategory = category; filter(); });
      categoryButtons.set(category, button);
      $('docs-categories').append(item);
      const option = document.createElement('option');
      option.value = category;
      option.textContent = category;
      $('docs-category').append(option);
    });
    $('docs-search').addEventListener('input', filter);
    $('docs-category').addEventListener('change', (event) => { selectedCategory = event.target.value; filter(); });

    const authDialog = $('docs-auth');
    $('docs-authorize').addEventListener('click', () => { authDialog.showModal(); $('docs-token').focus(); });
    $('docs-auth-close').addEventListener('click', () => authDialog.close());
    authDialog.addEventListener('close', () => { $('docs-token').value = ''; });
    const updateToken = (value) => {
      token = value.trim().replace(/^Bearer\s+/i, '');
      $('docs-auth-status').textContent = token ? 'Token set · this tab only' : 'No token set';
      $('docs-auth-status').dataset.connected = String(!!token);
      $('docs-authorize').textContent = token ? 'Change token' : 'Set token';
      authDialog.close();
    };
    $('docs-auth-form').addEventListener('submit', (event) => { event.preventDefault(); updateToken($('docs-token').value); });
    $('docs-auth-clear').addEventListener('click', () => updateToken(''));
    $('docs-cancel').addEventListener('click', () => {
      if (activeRequest) { activeRequest.cancelled = true; activeRequest.controller.abort(); }
    });

    const copy = async (text, feedback) => {
      let copied = false;
      try {
        if (navigator.clipboard?.writeText) { await navigator.clipboard.writeText(text); copied = true; }
      } catch (error) { copied = false; }
      if (!copied) {
        const focused = document.activeElement;
        const input = document.createElement('textarea');
        input.className = 'sr-only';
        input.value = text;
        document.body.append(input);
        input.select();
        try { copied = document.execCommand('copy'); } catch (error) { copied = false; }
        input.remove();
        if (focused?.isConnected) focused.focus({ preventScroll: true });
      }
      feedback.textContent = copied ? 'cURL copied.' : 'Select and copy the cURL example below.';
    };

    const renderOperation = (operation, card) => {
      if (card.dataset.rendered) return;
      card.dataset.rendered = 'true';
      const body = clone('tpl-doc-operation-body');
      const find = (selector) => body.querySelector(selector);
      find('[data-auth]').textContent = core.authLabel(operation);
      find('[data-description]').textContent = operation.description || '';
      find('[data-permalink]').href = '#' + operation.operationId;
      if (operation['x-required-scope']) {
        find('[data-scope]').hidden = false;
        find('[data-scope]').textContent = operation['x-required-scope'];
      }
      find('[data-content-type]').textContent = operation.contentType;
      find('[data-no-fields]').hidden = operation.fields.length !== 0;
      const renderRules = (target, rules) => {
        rules.forEach((rule) => {
          const item = clone('tpl-doc-rule');
          item.textContent = rule;
          target.append(item);
        });
      };
      const renderSchema = (target, schema) => {
        core.schemaRows(spec, schema).forEach((field) => {
          const row = clone('tpl-doc-schema-row');
          row.querySelector('[data-name]').textContent = field.name;
          row.querySelector('[data-type]').textContent = field.type;
          row.querySelector('[data-description]').textContent = field.description;
          target.append(row);
        });
      };
      find('[data-requirements-section]').hidden = !operation.requirements.length;
      renderRules(find('[data-requirements]'), operation.requirements);
      if (operation.bodySchema) {
        find('[data-request-schema-panel]').hidden = false;
        find('[data-request-schema]').textContent = JSON.stringify(operation.bodySchema, null, 2);
      }
      const inputs = new Map();
      operation.fields.forEach((field, index) => {
        const row = clone('tpl-doc-field');
        row.querySelector('[data-name]').textContent = field.name;
        row.querySelector('[data-meta]').textContent = [field.in === 'body' ? 'form' : field.in, core.typeOf(spec, field.schema), field.required ? 'required' : field.schema['x-required-when'] ? 'conditional' : 'optional'].join(' · ');
        row.querySelector('[data-description]').textContent = field.description || '';
        const rules = core.constraints(spec, field.schema);
        row.querySelector('[data-constraints]').hidden = !rules.length;
        renderRules(row.querySelector('[data-constraints]'), rules);
        if (field.schema.contentSchema) {
          const reference = clone('tpl-doc-content-schema');
          reference.querySelector('[data-content-example]').textContent = JSON.stringify(field.schema['x-content-example'] ?? core.example(spec, field.schema.contentSchema), null, 2);
          renderSchema(reference.querySelector('[data-content-schema]'), field.schema.contentSchema);
          row.querySelector('[data-content-reference]').append(reference);
        }
        let input = row.querySelector('input');
        if (field.schema.enum) {
          input.hidden = true;
          input = row.querySelector('select');
          if (!field.required) {
            const blank = document.createElement('option');
            blank.value = '';
            blank.textContent = 'Not supplied';
            input.append(blank);
          }
          field.schema.enum.forEach((value) => {
            const option = document.createElement('option');
            option.value = String(value);
            option.textContent = String(value);
            input.append(option);
          });
        } else if (field.schema.contentMediaType === 'application/json') {
          input.hidden = true;
          input = row.querySelector('textarea');
        } else if (core.secret(field)) input.type = 'password';
        input.hidden = false;
        input.id = operation.operationId + '-field-' + index;
        row.querySelector('label').htmlFor = input.id;
        if (!core.secret(field)) input.value = field.schema.example ?? field.schema.default ?? (field.required && field.schema.enum ? field.schema.enum[0] : '');
        inputs.set(field.key, input);
        find('[data-fields]').append(row);
      });
      const values = () => Object.fromEntries([...inputs].map(([key, input]) => [key, input.value]));
      const preview = () => {
        try { find('[data-curl]').textContent = core.curl(operation, values(), location.origin); }
        catch (error) { find('[data-curl]').textContent = error.message; }
      };
      find('.docs-request-form').addEventListener('input', preview);
      find('.docs-request-form').addEventListener('change', preview);
      find('[data-copy-curl]').addEventListener('click', () => {
        try { copy(core.curl(operation, values(), location.origin), find('[data-copy-status]')); }
        catch (error) { find('[data-copy-status]').textContent = error.message; }
      });
      preview();
      const codeSelect = find('[data-response-code]');
      Object.keys(operation.responses).forEach((code) => {
        const option = document.createElement('option');
        option.value = code;
        option.textContent = code;
        codeSelect.append(option);
      });
      const showReference = () => {
        const reference = core.resolve(spec, operation.responses[codeSelect.value]);
        const schema = reference.content?.['application/json']?.schema;
        find('[data-response-description]').textContent = reference.description;
        find('[data-response-example]').textContent = schema ? JSON.stringify(core.example(spec, schema), null, 2) : 'No response body.';
        find('[data-schema]').replaceChildren();
        find('[data-schema-panel]').hidden = !schema;
        if (schema) renderSchema(find('[data-schema]'), schema);
      };
      codeSelect.addEventListener('change', showReference);
      showReference();
      find('.docs-request-form').addEventListener('submit', async (event) => {
        event.preventDefault();
        if (activeRequest) return;
        const result = find('[data-result]');
        result.hidden = false;
        find('[data-headers]').textContent = '';
        let request;
        try { request = core.buildRequest(operation, values(), token); }
        catch (error) {
          find('[data-status]').textContent = 'Request not sent';
          find('[data-response]').textContent = error.message;
          result.dataset.outcome = 'error';
          return;
        }
        const controller = new AbortController();
        const running = { controller, cancelled: false, timedOut: false };
        activeRequest = running;
        const started = performance.now();
        const timer = setTimeout(() => { running.timedOut = true; controller.abort(); }, 45000);
        $('docs-active-request').hidden = false;
        document.querySelectorAll('.docs-request-form button[type=submit]').forEach((button) => { button.disabled = true; });
        find('.docs-request-form').setAttribute('aria-busy', 'true');
        find('[data-send-label]').textContent = 'Sending…';
        find('[data-status]').textContent = 'Waiting for response…';
        find('[data-response]').textContent = '';
        delete result.dataset.outcome;
        try {
          const response = await core.send(request, { signal: controller.signal });
          find('[data-response]').textContent = response.body;
          find('[data-status]').textContent = response.status + ' · ' + Math.round(performance.now() - started) + ' ms';
          find('[data-headers]').textContent = response.headers;
          result.dataset.outcome = response.ok ? 'success' : 'error';
        } catch (error) {
          result.dataset.outcome = 'error';
          find('[data-status]').textContent = running.cancelled ? 'Stopped waiting' : 'Request failed';
          find('[data-response]').textContent = running.cancelled ? 'Stopped waiting for the response. The device may still complete this request.' : running.timedOut ? 'No response within 45 seconds. Check the device connection before retrying.' : 'Cannot reach the API. Check the device connection and try again.';
        } finally {
          clearTimeout(timer);
          activeRequest = null;
          $('docs-active-request').hidden = true;
          find('.docs-request-form').setAttribute('aria-busy', 'false');
          find('[data-send-label]').textContent = 'Send request';
          document.querySelectorAll('.docs-request-form button[type=submit]').forEach((button) => { button.disabled = false; });
        }
      });
      if (activeRequest) find('button[type=submit]').disabled = true;
      card.querySelector('[data-body]').append(body);
    };
    operations.forEach((operation) => {
      const card = clone('tpl-doc-operation');
      card.id = operation.operationId;
      card.dataset.method = operation.method;
      card.querySelector('[data-method]').textContent = operation.method;
      card.querySelector('[data-path]').textContent = operation.path;
      card.querySelector('[data-summary]').textContent = operation.summary;
      card.addEventListener('toggle', () => {
        if (!card.open) return;
        renderOperation(operation, card);
        history.replaceState(null, '', '#' + operation.operationId);
      });
      cards.set(operation.operationId, card);
      $('docs-operations').append(card);
    });
    const revealHash = () => {
      const id = location.hash.slice(1).split('/').pop();
      const operation = operations.find((item) => item.operationId === id);
      if (!operation) return;
      selectedCategory = categories[0];
      $('docs-search').value = '';
      filter();
      const card = cards.get(id);
      card.open = true;
      renderOperation(operation, card);
      card.scrollIntoView({ block: 'start' });
    };
    window.addEventListener('hashchange', revealHash);
    filter();
    status.hidden = true;
    $('api-explorer').hidden = false;
    revealHash();
  } catch (error) {
    status.className = 'docs-notice err';
    status.textContent = 'API documentation could not be loaded. Reload this page or download the OpenAPI definition above.';
  }
})();
