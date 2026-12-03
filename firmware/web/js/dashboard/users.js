(() => {
  const kvm = window.kvm;
  const $ = (id) => document.getElementById(id);
  const toggle = $('multiple-accounts');
  const add = $('add-user');
  const list = $('user-list');
  const dialog = $('user-dialog');
  const removeDialog = $('remove-user-dialog');
  const form = $('user-form');
  const username = $('managed-username');
  const password = $('managed-password');
  const submit = form.querySelector('[type=submit]');
  const remove = $('confirm-remove-user');
  let editing = '';
  let removing = '';
  let loading = false;

  const say = (id, message, ok = false) => {
    $(id).className = ok ? 'ok' : 'err';
    $(id).textContent = message;
  };

  const syncMode = () => {
    toggle.setAttribute('aria-checked', String(kvm.multipleAccounts));
    $('manage-users').hidden = !kvm.multipleAccounts;
  };

  toggle.addEventListener('click', async () => {
    if (!kvm.admin) return;
    toggle.disabled = true;
    say('account-mode-status', '');
    try {
      const result = await kvm.api('/api/account-mode', {
        method: 'PUT', body: new URLSearchParams({ enabled: String(!kvm.multipleAccounts) }),
      });
      if (!result?.ok) {
        say('account-mode-status', kvm.message(result?.data, 'The setting could not be saved.'));
        return;
      }
      kvm.multipleAccounts = result.data.multipleAccounts;
      syncMode();
      document.dispatchEvent(new Event('kvm:account-mode'));
      const name = $('whoami-name').textContent;
      say('account-mode-status', kvm.multipleAccounts ? `Multiple accounts enabled. Your username is ${name}.` : 'Additional accounts are paused. Their settings are saved.', true);
    } finally {
      toggle.disabled = false;
    }
  });

  const openUser = (user) => {
    form.reset();
    editing = user?.username || '';
    username.value = editing;
    password.required = !editing;
    $('user-dialog-title').textContent = editing ? 'Edit user' : 'Add user';
    $('managed-password-help').textContent = editing ? 'Leave blank to keep the current password.' : 'Use at least 8 characters. This user can change their password after signing in.';
    say('user-form-status', '');
    dialog.showModal();
    username.focus();
  };
  add.addEventListener('click', () => openUser());
  $('close-user-dialog').addEventListener('click', () => dialog.close());
  dialog.addEventListener('close', () => form.reset());
  $('cancel-remove-user').addEventListener('click', () => removeDialog.close());

  const renderUser = (user) => {
    const row = document.createElement('li');
    const details = document.createElement('div');
    const name = document.createElement('strong');
    name.textContent = user.username;
    const role = document.createElement('small');
    role.className = 'muted';
    role.textContent = user.role === 'admin' ? 'Administrator' : 'Operator';
    details.append(name, role);
    row.append(details);
    if (user.role === 'operator') {
      const actions = document.createElement('div');
      actions.className = 'user-actions';
      const edit = document.createElement('button');
      edit.textContent = 'Edit';
      edit.setAttribute('aria-label', 'Edit ' + user.username);
      edit.addEventListener('click', () => openUser(user));
      const del = document.createElement('button');
      del.textContent = 'Delete';
      del.setAttribute('aria-label', 'Delete ' + user.username);
      del.addEventListener('click', () => {
        removing = user.username;
        $('remove-user-description').textContent = 'Delete ' + removing + ' and sign out their sessions?';
        say('remove-user-status', '');
        removeDialog.showModal();
      });
      actions.append(edit, del);
      row.append(actions);
    }
    return row;
  };

  const loadUsers = async () => {
    if (loading || !kvm.admin || !kvm.multipleAccounts) return;
    loading = true;
    add.disabled = true;
    try {
      const result = await kvm.api('/api/users');
      if (!result?.ok) {
        say('users-status', kvm.message(result?.data, 'The users could not be loaded.'));
        return;
      }
      const { users, max } = result.data;
      list.replaceChildren(...users.map(renderUser));
      $('user-capacity').textContent = `${users.length} of ${max} accounts in use`;
      add.disabled = users.length >= max;
    } finally {
      loading = false;
    }
  };

  form.addEventListener('submit', async (event) => {
    event.preventDefault();
    if (submit.disabled) return;
    const wasEditing = Boolean(editing);
    const body = new URLSearchParams(new FormData(form));
    submit.disabled = true;
    dialog.setAttribute('aria-busy', 'true');
    try {
      const path = wasEditing ? '/api/users/' + encodeURIComponent(editing) : '/api/users';
      const result = await kvm.api(path, { method: wasEditing ? 'PUT' : 'POST', body });
      if (!result?.ok) {
        say('user-form-status', kvm.message(result?.data, 'The user could not be saved.'));
        return;
      }
      dialog.close();
      say('users-status', wasEditing ? 'User updated.' : 'User added.', true);
      await loadUsers();
    } finally {
      submit.disabled = false;
      dialog.removeAttribute('aria-busy');
    }
  });

  remove.addEventListener('click', async () => {
    remove.disabled = true;
    try {
      const result = await kvm.api('/api/users/' + encodeURIComponent(removing), { method: 'DELETE' });
      if (!result?.ok) {
        say('remove-user-status', kvm.message(result?.data, 'The user could not be deleted.'));
        return;
      }
      removeDialog.close();
      say('users-status', 'User deleted.', true);
      await loadUsers();
    } finally {
      remove.disabled = false;
    }
  });

  document.addEventListener('kvm:view', (event) => {
    if (event.detail === 'settings') syncMode();
    if (event.detail === 'users') {
      say('users-status', '');
      loadUsers();
    } else {
      dialog.close();
      removeDialog.close();
    }
  });
  document.addEventListener('kvm:account-mode', syncMode);
})();
