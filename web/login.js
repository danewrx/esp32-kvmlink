(() => {
  const kvm = window.kvm;

  const form = document.getElementById('login');
  const error = document.getElementById('login-error');
  const username = document.getElementById('username');
  const password = document.getElementById('password');

  const fail = (text) => {
    error.textContent = text;
    error.hidden = false;
    username.focus();
  };

  // Back from the dashboard after signing in lands here from the page cache
  window.addEventListener('pageshow', (e) => {
    if (e.persisted && kvm.signedIn()) kvm.toDashboard();
  });
  if (kvm.signedIn()) {
    kvm.toDashboard();
    return;
  }

  if (new URLSearchParams(location.search).get('reason') === 'expired') {
    fail('Your session has ended. Sign in again.');
  }

  const dialog = document.getElementById('recovery');
  const forgot = document.getElementById('forgot');
  let loaded = false;

  forgot.addEventListener('click', async (e) => {
    e.preventDefault();
    if (!loaded) {
      const r = await kvm.api('/api/recovery', { anonymous: true });
      if (!r) return;
      if (!r.ok) {
        fail(kvm.message(r.data, 'The instructions could not be loaded.'));
        return;
      }
      kvm.fill(dialog, r.data);
      dialog.querySelector('#recovery-options').replaceChildren(
        ...r.data.options.map((option) => kvm.fill(kvm.tpl('tpl-recovery-option'), option)),
      );
      loaded = true;
    }
    dialog.showModal();
  });

  document.getElementById('recovery-close').addEventListener('click', () => dialog.close());

  // a click on the dimmed area around the dialog closes it
  dialog.addEventListener('click', (e) => {
    if (e.target === dialog) dialog.close();
  });

  form.addEventListener('submit', async (e) => {
    e.preventDefault();
    const body = new URLSearchParams({ username: username.value, password: password.value });
    password.value = '';

    const r = await kvm.api('/api/login', { method: 'POST', body, anonymous: true });
    if (!r) {
      fail('Cannot reach the board.');
    } else if (r.ok) {
      kvm.startSession(r.data.token, r.data.user);
      kvm.toDashboard();
    } else {
      fail(kvm.message(r.data, 'The sign-in failed.'));
    }
  });
})();
