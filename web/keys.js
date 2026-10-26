(() => {
  if (!window.kvm.signedIn()) return;

  const { api, tpl, fill } = window.kvm;

  const panel = document.getElementById('view-account');
  const result = document.getElementById('keys-result');
  const list = document.getElementById('keys-list');
  const form = document.getElementById('key-form');
  const dialog = document.getElementById('key-dialog');
  const formResult = document.getElementById('key-form-result');
  const addKey = document.getElementById('add-key');

  addKey.addEventListener('click', () => {
    formResult.replaceChildren();
    dialog.showModal();
    nameInput.focus();
  });
  document.getElementById('close-key-dialog').addEventListener('click', () => dialog.close());
  const groupsEl = document.getElementById('scope-groups');
  const nameInput = document.getElementById('key-name');
  const expirySelect = document.getElementById('key-expiry');
  const customDays = document.getElementById('key-custom-days');
  const expiryWarning = document.getElementById('key-expiry-warning');
  const allBox = document.getElementById('scope-all');
  const logBox = document.getElementById('scope-log');
  const submit = form.querySelector('button[type="submit"]');

  let scopeInfo = null;
  let expiry = null;

  const say = (text, className) => {
    const message = document.createElement('p');
    message.className = className;
    message.textContent = text;
    result.replaceChildren(message);
  };

  const children = (group) => panel.querySelectorAll('input[data-parent="' + group + '"]');

  const syncScopes = () => {
    let all = true;
    let some = false;
    panel.querySelectorAll('.scope-parent').forEach((parent) => {
      const boxes = [...children(parent.dataset.group)];
      const checked = boxes.filter((b) => b.checked).length;
      parent.checked = checked === boxes.length;
      parent.indeterminate = checked > 0 && checked < boxes.length;
      all = all && parent.checked;
      some = some || checked > 0;
    });
    allBox.checked = all;
    allBox.indeterminate = some && !all;
  };

  const chosenOption = () => (expiry ? expiry.options.find((o) => o.id === expirySelect.value) : null);

  const syncExpiry = () => {
    const option = chosenOption();
    customDays.hidden = !(option && option.custom);
    customDays.placeholder = (option && option.placeholder) || '';
    expiryWarning.hidden = !(option && option.warning);
    expiryWarning.textContent = (option && option.warning) || '';
  };

  const applyExpiry = (data) => {
    const changed = JSON.stringify(data) !== JSON.stringify(expiry);
    expiry = data;
    if (changed || !expirySelect.options.length) {
      const previous = expirySelect.value;
      expirySelect.replaceChildren(...data.options.map((o) => new Option(o.label, o.id)));
      expirySelect.value = data.options.some((o) => o.id === previous) ? previous : data.default;
    }
    syncExpiry();
  };

  const resetForm = () => {
    form.reset();
    if (expiry) expirySelect.value = expiry.default;
    syncScopes();
    syncExpiry();
  };

  const loadScopes = async () => {
    const r = await api('/api/scopes');
    if (!r || !r.ok) return false;
    scopeInfo = r.data;

    document.getElementById('scope-all-label').textContent = scopeInfo.allLabel;
    document.getElementById('scope-all-name').textContent = scopeInfo.all;
    document.getElementById('scope-log-label').textContent = scopeInfo.logLabel;
    document.getElementById('scope-log-name').textContent = scopeInfo.log;
    logBox.value = scopeInfo.log;

    const nodes = scopeInfo.groups.map((group) => {
      const node = fill(tpl('tpl-scope-group'), { label: group.label, scope: group.scope });
      node.querySelector('.scope-parent').dataset.group = group.scope;
      group.actions.forEach((a) => {
        const child = fill(tpl('tpl-scope-child'), { label: a.label, scope: a.scope });
        const box = child.querySelector('input');
        box.value = a.scope;
        box.dataset.parent = group.scope;
        node.append(child);
      });
      return node;
    });
    groupsEl.replaceChildren(...nodes);
    syncScopes();
    return true;
  };

  const setCell = (cell, text, className) => {
    if (!className) {
      cell.textContent = text;
      return;
    }
    const span = document.createElement('span');
    span.className = className;
    span.textContent = text;
    cell.replaceChildren(span);
  };

  const refreshList = async () => {
    if (!scopeInfo && !(await loadScopes())) return;
    const r = await api('/api/keys');
    if (!r || !r.ok) return;

    const { keys, max } = r.data;
    applyExpiry(r.data.expiry);

    const node = fill(tpl('tpl-keys'), { usage: keys.length + ' of ' + max + ' keys in use.', notice: r.data.notice || '' });
    node.querySelector('[data-f="notice"]').hidden = !r.data.notice;
    node.querySelector('[data-f="empty"]').hidden = keys.length > 0;
    node.querySelector('.table-wrap').hidden = keys.length === 0;

    const body = node.querySelector('tbody');
    keys.forEach((k) => {
      const row = fill(tpl('tpl-key-row'), {
        name: k.name,
        access: k.access,
        created: k.created ? window.kvm.when(k.created, 'date') : '-',
      });
      const expires = row.querySelector('[data-f="expires"]');
      if (!k.expires) setCell(expires, 'Never', 'warn');
      else if (k.expired) setCell(expires, 'Expired', 'err');
      else setCell(expires, window.kvm.when(k.expires, 'date'));
      const lastUsed = row.querySelector('[data-f="lastUsed"]');
      if (k.lastUsed) setCell(lastUsed, window.kvm.when(k.lastUsed));
      else setCell(lastUsed, 'not since restart', 'muted');

      row.classList.toggle('inactive', !k.active);

      const revoke = row.querySelector('button');
      revoke.dataset.id = k.id;
      revoke.dataset.name = k.name;
      body.append(row);
    });
    list.replaceChildren(node);
  };

  form.addEventListener('submit', async (e) => {
    e.preventDefault();
    const option = chosenOption();
    if (!option) return;
    const days = option.custom ? customDays.value : option.days;
    const scopes = [...form.querySelectorAll('input[name="scope"]:checked')].map((box) => box.value);

    submit.disabled = true;
    const r = await api('/api/keys', {
      method: 'POST',
      body: new URLSearchParams({ name: nameInput.value, scopes: scopes.join(','), expires_in_days: String(days) }),
    });
    submit.disabled = false;
    if (r && r.status === 401) return;

    if (!r || !r.ok) {
      formResult.textContent = r ? window.kvm.message(r.data, 'The key could not be created.') : 'Cannot reach the board.';
      formResult.className = 'err';
      return;
    }

    const box = fill(tpl('tpl-new-key'), { name: r.data.info.name });
    box.querySelector('#new-key-value').value = r.data.key;
    result.replaceChildren(box);
    dialog.close();
    box.querySelector('#new-key-value').focus();
    resetForm();
    refreshList();
  });

  list.addEventListener('click', async (e) => {
    const button = e.target.closest('button[data-id]');
    if (!button) return;
    if (!window.confirm('Revoke "' + button.dataset.name + '"? Anything using it will stop working.')) return;

    const r = await api('/api/keys/' + encodeURIComponent(button.dataset.id), { method: 'DELETE' });
    if (!r || r.status === 401) return;
    if (r.ok) say('Key revoked.', 'ok');
    else say(window.kvm.message(r.data, 'The key could not be revoked.'), 'err');
    refreshList();
  });

  panel.addEventListener('change', (e) => {
    const t = e.target;
    if (t === allBox) {
      panel.querySelectorAll('input[data-parent]').forEach((b) => { b.checked = t.checked; });
      syncScopes();
    } else if (t.classList.contains('scope-parent')) {
      children(t.dataset.group).forEach((b) => { b.checked = t.checked; });
      syncScopes();
    } else if (t.dataset.parent) {
      syncScopes();
    } else if (t === expirySelect) {
      syncExpiry();
    }
  });

  panel.addEventListener('click', (e) => {
    const button = e.target.closest('[data-copy]');
    if (!button) return;
    const input = document.getElementById(button.dataset.copy);
    input.select();
    let copied = false;
    try {
      copied = document.execCommand('copy');
    } catch (err) {
      copied = false;
    }
    button.textContent = copied ? 'Copied' : 'Press Ctrl+C';
  });

  document.addEventListener('kvm:view', (e) => {
    if (e.detail === 'account') refreshList();
    else if (dialog.open) dialog.close();
  });

})();
