(() => {
  const kvm = window.kvm;
  const form = document.getElementById('login');
  const error = document.getElementById('login-error');
  const username = document.getElementById('username');
  const password = document.getElementById('password');
  let multipleAccounts;
  const signInField = () => multipleAccounts ? username : password;

  const fail = (text) => {
    error.textContent = text;
    error.hidden = false;
    signInField().focus();
  };

  // Back from the dashboard after signing in lands here from the page cache
  window.addEventListener('pageshow', (e) => {
    if (e.persisted && kvm.signedIn()) kvm.toDashboard();
  });
  if (kvm.signedIn()) {
    kvm.toDashboard();
    return;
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

  const submit = form.querySelector('button[type="submit"]');
  const submitLabel = submit.querySelector('[data-submit-label]');
  const submitSpinner = submit.querySelector('.login-submit-spinner');
  const status = document.getElementById('login-status');
  let submitting = false;
  const setSubmitting = (value) => {
    submitting = value;
    form.setAttribute('aria-busy', String(value));
    submit.disabled = value;
    username.disabled = value;
    password.disabled = value;
    submitSpinner.hidden = !value;
    submitLabel.textContent = value ? 'Signing in…' : 'Sign in';
    status.textContent = value ? 'Signing in…' : '';
  };

  const loadAccountMode = async () => {
    setSubmitting(true);
    submitLabel.textContent = 'Loading…';
    const result = await kvm.api('/api/account-mode', { anonymous: true, timeoutMs: 5000 });
    if (typeof result?.data?.multipleAccounts !== 'boolean') {
      setSubmitting(false);
      submitLabel.textContent = 'Try again';
      fail('The sign-in form could not be loaded.');
      return;
    }
    multipleAccounts = result.data.multipleAccounts;
    document.getElementById('login-username').hidden = !multipleAccounts;
    error.hidden = true;
    if (new URLSearchParams(location.search).get('reason') === 'expired') {
      fail('Your session has ended. Sign in again.');
    }
    setSubmitting(false);
    signInField().focus({ preventScroll: true });
  };

  document.addEventListener('DOMContentLoaded', async () => {
    await Promise.allSettled([window.projectReady, loadAccountMode()]);
    document.querySelector('main').hidden = false;
    document.getElementById('backdrop').hidden = false;
    signInField().focus({ preventScroll: true });
  }, { once: true });
  window.addEventListener('pageshow', (event) => {
    if (event.persisted && !kvm.signedIn() && !submitting) loadAccountMode();
  });

  form.addEventListener('submit', async (e) => {
    e.preventDefault();
    if (submitting) return;
    if (multipleAccounts === undefined) {
      await loadAccountMode();
      return;
    }
    const body = new URLSearchParams({ password: password.value });
    if (multipleAccounts) body.set('username', username.value);
    password.value = '';
    error.hidden = true;
    setSubmitting(true);

    const r = await kvm.api('/api/login', { method: 'POST', body, anonymous: true });
    if (r?.ok) {
      submitLabel.textContent = 'Opening dashboard…';
      status.textContent = 'Signed in. Opening dashboard…';
      kvm.startSession(r.data.token, r.data.user);
      kvm.toDashboard();
      return;
    }
    setSubmitting(false);
    fail(r ? kvm.message(r.data, 'The sign-in failed.') : 'Cannot reach the board.');
  });
  setSubmitting(false);
})();
