(() => {
  const kvm = window.kvm;
  document.addEventListener('DOMContentLoaded', async () => {
    try { await window.projectReady; } catch (error) { /* The shared loader displays the error. */ }
    document.querySelector('main').hidden = false;
    document.getElementById('backdrop').hidden = false;
    document.getElementById('username').focus({ preventScroll: true });
  }, { once: true });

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

  form.addEventListener('submit', async (e) => {
    e.preventDefault();
    if (submitting) return;
    const body = new URLSearchParams({ username: username.value, password: password.value });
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
