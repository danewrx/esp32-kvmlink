(() => {
  if (!window.kvm.signedIn()) return;

  const { api, tpl, fill } = window.kvm;

  const panel = document.getElementById('view-account');
  const result = document.getElementById('keys-result');
  const list = document.getElementById('keys-list');
  const form = document.getElementById('key-form');
  const dialog = document.getElementById('key-dialog');
  const newKeyDialog = document.getElementById('new-key-dialog');
  const newKeyResult = document.getElementById('new-key-result');
  const formResult = document.getElementById('key-form-result');
  const addKey = document.getElementById('add-key');
  const refreshKeys = document.getElementById('keys-refresh');
  const searchKeys = document.getElementById('keys-search');
  const kvmFilter = document.getElementById('keys-kvm-filter');
  const stateFilter = document.getElementById('keys-state-filter');
  const listError = document.getElementById('keys-list-error');

  addKey.addEventListener('click', () => {
    formResult.replaceChildren();
    dialog.showModal();
    nameInput.focus();
    loadScopes(null);
  });
  document.getElementById('close-key-dialog').addEventListener('click', () => dialog.close());
  document.getElementById('close-new-key-dialog').addEventListener('click', () => newKeyDialog.close());
  document.getElementById('done-new-key').addEventListener('click', () => newKeyDialog.close());
  newKeyDialog.addEventListener('close', () => {
    newKeyResult.replaceChildren();
    if (!panel.hidden) addKey.focus();
  });
  const groupsEl = document.getElementById('scope-groups');
  const nameInput = document.getElementById('key-name');
  const kvmSelect = document.getElementById('key-kvm');
  const expirySelect = document.getElementById('key-expiry');
  const customDays = document.getElementById('key-custom-days');
  const expiryWarning = document.getElementById('key-expiry-warning');
  const allBox = document.getElementById('scope-all');
  const logBox = document.getElementById('scope-log');
  const submit = form.querySelector('button[type="submit"]');

  let scopeInfo = null;
  let expiry = null;
  let scopeRequest = 0;
  let scopeLoading = false;
  let creating = false;
  let keysData = null;
  let listRequest = 0;

  const syncFormState = () => {
    const scopesReady = scopeInfo && scopeInfo.kvm === kvmSelect.value && !scopeLoading;
    submit.disabled = creating || !scopesReady || !expiry;
    kvmSelect.disabled = creating;
    nameInput.disabled = creating;
    expirySelect.disabled = creating || !expiry;
    customDays.disabled = creating;
    form.querySelectorAll('.scopes input').forEach((input) => { input.disabled = creating || !scopesReady; });
  };

  dialog.addEventListener('close', () => {
    scopeRequest++;
    scopeLoading = false;
    scopeInfo = null;
    syncFormState();
  });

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
    if (scopeInfo) kvmSelect.value = scopeInfo.kvm;
    if (expiry) expirySelect.value = expiry.default;
    syncScopes();
    syncExpiry();
  };

  const loadScopes = async (profileId) => {
    const request = ++scopeRequest;
    scopeLoading = true;
    scopeInfo = null;
    groupsEl.replaceChildren();
    allBox.checked = false;
    allBox.indeterminate = false;
    logBox.checked = false;
    syncFormState();
    try {
      const r = await api('/api/scopes' + (profileId === null ? '' : '?kvm=' + encodeURIComponent(profileId)));
      if (request !== scopeRequest) return false;
      if (!r || !r.ok) {
        if (r?.status !== 401) {
          formResult.textContent = r ? window.kvm.message(r.data, 'The permissions could not be loaded.') : 'Cannot reach the board.';
          formResult.className = 'err';
        }
        return false;
      }
      scopeInfo = r.data;
      kvmSelect.replaceChildren(...scopeInfo.profiles.map((profile) => new Option(profile.name, profile.id)));
      kvmSelect.value = scopeInfo.kvm;
      document.getElementById('key-kvm-help').textContent = scopeInfo.profileHelp;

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
    } finally {
      if (request === scopeRequest) {
        scopeLoading = false;
        syncFormState();
      }
    }
  };

  kvmSelect.addEventListener('change', () => {
    formResult.replaceChildren();
    loadScopes(kvmSelect.value);
  });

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

  const renderList = () => {
    if (!keysData) return;
    const terms = searchKeys.value.trim().toLocaleLowerCase().split(/\s+/).filter(Boolean);
    const filtered = keysData.keys.filter((key) => {
      if (kvmFilter.value && key.kvm !== kvmFilter.value) return false;
      if (stateFilter.value && key.state !== stateFilter.value) return false;
      const text = [key.name, key.kvmName, key.kvm, key.access, key.owner, key.stateLabel].join(' ').toLocaleLowerCase();
      return terms.every((term) => text.includes(term));
    });
    document.getElementById('keys-used').textContent = keysData.keys.length;
    document.getElementById('keys-capacity').textContent = keysData.max;
    document.getElementById('keys-usage').max = keysData.max;
    document.getElementById('keys-usage').value = keysData.keys.length;
    document.getElementById('keys-overview').hidden = false;
    document.getElementById('keys-matched-count').textContent = filtered.length;
    document.getElementById('keys-filter-summary').hidden = !terms.length && !kvmFilter.value && !stateFilter.value;
    const node = fill(tpl('tpl-keys'), { notice: keysData.notice || '' });
    node.querySelector('[data-f="notice"]').hidden = !keysData.notice;
    node.querySelector('[data-empty]').hidden = keysData.keys.length > 0;
    node.querySelector('[data-no-matches]').hidden = !keysData.keys.length || filtered.length > 0;
    node.querySelector('.keys-table-wrap').hidden = !filtered.length;
    const body = node.querySelector('.key-entries');
    filtered.forEach((k) => {
      const row = fill(tpl('tpl-key-row'), {
        name: k.name,
        kvmName: k.kvmName,
        access: k.access,
        stateLabel: k.stateLabel,
        created: k.created ? window.kvm.when(k.created, 'date') : '-',
      });
      row.dataset.state = k.state;
      row.querySelector('.key-access-text').title = k.access;
      const expires = row.querySelector('[data-f="expires"]');
      if (!k.expires) setCell(expires, 'Never', 'muted');
      else setCell(expires, window.kvm.when(k.expires, 'date'), k.expired ? 'key-expiry-expired' : '');
      const lastUsed = row.querySelector('[data-f="lastUsed"]');
      const lastUsedDate = row.querySelector('[data-f="lastUsedDate"]');
      if (k.lastUsed) {
        setCell(lastUsed, window.kvm.when(k.lastUsed, 'date'));
        lastUsedDate.textContent = window.kvm.when(k.lastUsed, 'time');
        lastUsedDate.hidden = false;
      }
      else setCell(lastUsed, 'Not since restart', 'muted');
      const revoke = row.querySelector('button');
      revoke.dataset.id = k.id;
      revoke.dataset.name = k.name;
      revoke.setAttribute('aria-label', 'Revoke ' + k.name);
      body.append(row);
    });
    list.replaceChildren(node);
  };

  const refreshList = async () => {
    const request = ++listRequest;
    refreshKeys.disabled = true;
    try {
      const r = await api('/api/keys');
      if (request !== listRequest || r?.status === 401) return;
      if (!r || !r.ok) {
        listError.textContent = r ? window.kvm.message(r.data, 'The keys could not be loaded.') : 'Cannot reach the board.';
        listError.hidden = false;
        return;
      }
      listError.hidden = true;
      keysData = r.data;
      applyExpiry(keysData.expiry);
      addKey.disabled = false;
      syncFormState();
      const previousKvm = kvmFilter.value;
      const profiles = [...new Map(keysData.keys.map((key) => [key.kvm, key.kvmName])).entries()].sort((a, b) => a[1].localeCompare(b[1]));
      kvmFilter.replaceChildren(kvmFilter.options[0], ...profiles.map(([id, name]) => new Option(name, id)));
      kvmFilter.value = profiles.some(([id]) => id === previousKvm) ? previousKvm : '';
      const previousState = stateFilter.value;
      stateFilter.replaceChildren(stateFilter.options[0], ...keysData.states.map((state) => new Option(state.label, state.id)));
      stateFilter.value = keysData.states.some((state) => state.id === previousState) ? previousState : '';
      renderList();
    } finally {
      if (request === listRequest) refreshKeys.disabled = false;
    }
  };

  document.getElementById('keys-filters').addEventListener('submit', (event) => event.preventDefault());
  searchKeys.addEventListener('input', renderList);
  kvmFilter.addEventListener('change', renderList);
  stateFilter.addEventListener('change', renderList);
  document.getElementById('keys-clear-filters').addEventListener('click', () => {
    searchKeys.value = '';
    kvmFilter.value = '';
    stateFilter.value = '';
    renderList();
    searchKeys.focus();
  });
  refreshKeys.addEventListener('click', refreshList);

  form.addEventListener('submit', async (e) => {
    e.preventDefault();
    if (creating || scopeLoading || !scopeInfo || scopeInfo.kvm !== kvmSelect.value) return;
    const option = chosenOption();
    if (!option) return;
    const days = option.custom ? customDays.value : option.days;
    const scopes = [...form.querySelectorAll('input[name="scope"]:checked')].map((box) => box.value);

    const profileId = kvmSelect.value;
    creating = true;
    syncFormState();
    const r = await api('/api/keys', {
      method: 'POST',
      body: new URLSearchParams({ name: nameInput.value, kvm: profileId, scopes: scopes.join(','), expires_in_days: String(days) }),
    });
    creating = false;
    syncFormState();
    if (r && r.status === 401) return;

    if (!r || !r.ok) {
      formResult.textContent = r ? window.kvm.message(r.data, 'The key could not be created.') : 'Cannot reach the board.';
      formResult.className = 'err';
      return;
    }

    const box = fill(tpl('tpl-new-key'), { name: r.data.info.name, kvmName: r.data.info.kvmName });
    box.querySelector('#new-key-value').value = r.data.key;
    result.replaceChildren();
    dialog.close();
    newKeyResult.replaceChildren(box);
    newKeyDialog.showModal();
    box.querySelector('[data-copy]').focus();
    resetForm();
    refreshList();
  });

  list.addEventListener('click', async (e) => {
    const button = e.target.closest('button[data-id]');
    if (!button) return;
    if (!window.confirm('Revoke "' + button.dataset.name + '"? Anything using it will stop working.')) return;

    button.disabled = true;
    const r = await api('/api/keys/' + encodeURIComponent(button.dataset.id), { method: 'DELETE' });
    button.disabled = false;
    if (!r) { say('Cannot reach the board.', 'err'); return; }
    if (r.status === 401) return;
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

  newKeyDialog.addEventListener('click', async (e) => {
    const button = e.target.closest('[data-copy]');
    if (!button) return;
    const input = document.getElementById(button.dataset.copy);
    input.select();
    let copied = false;
    if (navigator.clipboard?.writeText) {
      try {
        await navigator.clipboard.writeText(input.value);
        copied = true;
      } catch (err) {
        copied = false;
      }
    }
    if (!newKeyDialog.open || !newKeyDialog.contains(button)) return;
    if (!copied) {
      input.focus();
      input.select();
      try {
        copied = document.execCommand('copy');
      } catch (err) {
        copied = false;
      }
    }
    button.querySelector('[data-copy-label]').textContent = copied ? 'Copied' : 'Copy manually';
    newKeyDialog.querySelector('.new-key-copy-status').textContent = copied ? 'Key copied to clipboard.' : 'Copy the selected key using your browser’s copy command.';
  });

  document.addEventListener('kvm:view', (e) => {
    if (e.detail === 'account' && window.kvm.admin) refreshList();
    else {
      if (dialog.open) dialog.close();
      if (newKeyDialog.open) newKeyDialog.close();
    }
  });

  syncFormState();

})();
