(() => {
  const { api, tpl, fill } = window.kvm;

  const panel = document.getElementById('keys-panel');
  const result = document.getElementById('keys-result');
  const list = document.getElementById('keys-list');
  const form = document.getElementById('key-form');
  const groupsEl = document.getElementById('scope-groups');
  const nameInput = document.getElementById('key-name');
  const expirySelect = document.getElementById('key-expiry');
  const customDays = document.getElementById('key-custom-days');
  const neverWarning = document.getElementById('key-never-warning');
  const clockNote = document.getElementById('key-clock-note');
  const submit = form.querySelector('button[type="submit"]');

  const MAX_DAYS = 3650;

  let scopeInfo = null;
  let clockSet = true;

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
    const top = document.getElementById('scope-all');
    top.checked = all;
    top.indeterminate = some && !all;
  };

  const syncExpiry = () => {
    customDays.hidden = expirySelect.value !== 'custom';
    neverWarning.hidden = expirySelect.value !== 'never';
  };

  const applyClock = () => {
    [...expirySelect.options].forEach((o) => { o.disabled = !clockSet && o.value !== 'never'; });
    if (!clockSet) expirySelect.value = 'never';
    clockNote.hidden = clockSet;
    syncExpiry();
  };

  const loadScopes = async () => {
    const r = await api('/api/scopes');
    if (!r || !r.ok) return false;
    scopeInfo = r.data;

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

  const describe = (scopes) => {
    const have = new Set(scopes);
    const parts = [];
    const total = scopeInfo.groups.reduce((n, g) => n + g.actions.length, 0);
    const held = scopeInfo.groups.map((g) => g.actions.filter((a) => have.has(a.scope)).length);

    if (total && held.reduce((n, c) => n + c, 0) === total) {
      parts.push('All actions');
    } else {
      scopeInfo.groups.forEach((g, i) => {
        if (!held[i]) return;
        parts.push(g.label + (held[i] < g.actions.length ? ' (' + held[i] + ' of ' + g.actions.length + ')' : ''));
      });
    }
    if (have.has(scopeInfo.log)) parts.push('Read log');
    return parts.join(', ');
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
    if (!window.kvm.signedIn()) return;
    if (!scopeInfo && !(await loadScopes())) return;
    const r = await api('/api/keys');
    if (!r || !r.ok) return;

    const { keys, max } = r.data;
    clockSet = r.data.clockSet;
    applyClock();

    const node = fill(tpl('tpl-keys'), { usage: keys.length + ' of ' + max + ' keys in use.' });
    node.querySelector('[data-f="clock"]').hidden = clockSet;
    node.querySelector('[data-f="empty"]').hidden = keys.length > 0;
    node.querySelector('table').hidden = keys.length === 0;

    const body = node.querySelector('tbody');
    keys.forEach((k) => {
      const row = fill(tpl('tpl-key-row'), {
        name: k.name,
        access: describe(k.scopes),
        created: k.created ? window.kvm.when(k.created, 'date') : '-',
      });
      if (!k.expires) setCell(row.querySelector('[data-f="expires"]'), 'Never', 'warn');
      else if (k.expired) setCell(row.querySelector('[data-f="expires"]'), 'Expired', 'err');
      else setCell(row.querySelector('[data-f="expires"]'), window.kvm.when(k.expires, 'date'));
      if (k.lastUsed) setCell(row.querySelector('[data-f="lastUsed"]'), window.kvm.when(k.lastUsed));
      else setCell(row.querySelector('[data-f="lastUsed"]'), 'not since restart', 'muted');

      const revoke = row.querySelector('button');
      revoke.dataset.id = k.id;
      revoke.dataset.name = k.name;
      body.append(row);
    });
    list.replaceChildren(node);
  };

  const days = () => {
    if (expirySelect.value === 'never') return 0;
    const text = expirySelect.value === 'custom' ? customDays.value : expirySelect.value;
    if (!/^\d{1,4}$/.test(text) || Number(text) < 1 || Number(text) > MAX_DAYS) return null;
    return Number(text);
  };

  form.addEventListener('submit', async (e) => {
    e.preventDefault();
    const name = nameInput.value.trim();
    if (!name) {
      say('The name must be 1 to 32 characters.', 'err');
      return;
    }
    const expiresIn = days();
    if (expiresIn === null) {
      say('Choose an expiration, or enter a number of days from 1 to ' + MAX_DAYS + '.', 'err');
      return;
    }

    const scopes = [...form.querySelectorAll('input[name="scope"]:checked')].map((box) => box.value);
    submit.disabled = true;
    const r = await api('/api/keys', {
      method: 'POST',
      body: new URLSearchParams({ name, scopes: scopes.join(','), expires_in_days: String(expiresIn) }),
    });
    submit.disabled = false;
    if (!r || r.status === 401) return;

    if (!r.ok) {
      say(window.kvm.errorText(r.data, 'The key could not be created.'), 'err');
      return;
    }

    const box = fill(tpl('tpl-new-key'), { name: r.data.info.name });
    box.querySelector('#new-key-value').value = r.data.key;
    result.replaceChildren(box);
    form.reset();
    syncScopes();
    applyClock();
    refreshList();
  });

  list.addEventListener('click', async (e) => {
    const button = e.target.closest('button[data-id]');
    if (!button) return;
    if (!window.confirm('Revoke "' + button.dataset.name + '"? Anything using it will stop working.')) return;

    const r = await api('/api/keys/' + encodeURIComponent(button.dataset.id), { method: 'DELETE' });
    if (!r || r.status === 401) return;
    if (r.ok) say('Key revoked.', 'ok');
    else say(window.kvm.errorText(r.data, 'The key could not be revoked.'), 'err');
    refreshList();
  });

  panel.addEventListener('change', (e) => {
    const t = e.target;
    if (t.id === 'scope-all') {
      panel.querySelectorAll('input[data-parent]').forEach((b) => { b.checked = t.checked; });
      syncScopes();
    } else if (t.classList.contains('scope-parent')) {
      children(t.dataset.group).forEach((b) => { b.checked = t.checked; });
      syncScopes();
    } else if (t.dataset.parent) {
      syncScopes();
    } else if (t.id === 'key-expiry') {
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

  panel.addEventListener('toggle', () => {
    if (panel.open) refreshList();
  });

  document.addEventListener('kvm:signin', refreshList);

  document.addEventListener('kvm:signout', () => {
    result.replaceChildren();
    list.replaceChildren();
    groupsEl.replaceChildren();
    scopeInfo = null;
    form.reset();
    syncScopes();
    applyClock();
  });

  syncExpiry();
  refreshList();
})();
