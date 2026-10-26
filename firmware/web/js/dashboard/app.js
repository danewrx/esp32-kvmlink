(() => {
  const kvm = window.kvm;

  // Back after signing out can restore this page from the cache
  const guard = () => {
    if (kvm.signedIn()) return true;
    kvm.toLogin();
    return false;
  };
  window.addEventListener('pageshow', (e) => {
    if (e.persisted) guard();
  });
  if (!guard()) return;

  const passwordForm = document.getElementById('password-form');
  const passwordMessage = document.getElementById('password-message');
  const passwordDialog = document.getElementById('password-dialog');

  document.getElementById('change-password').addEventListener('click', () => {
    passwordMessage.textContent = '';
    passwordDialog.showModal();
    document.getElementById('current-password').focus();
  });
  document.getElementById('close-password-dialog').addEventListener('click', () => passwordDialog.close());
  passwordDialog.addEventListener('close', () => passwordForm.reset());
  document.addEventListener('kvm:view', (event) => {
    if (event.detail !== 'account' && passwordDialog.open) passwordDialog.close();
  });

  document.body.classList.remove('pending');
  document.getElementById('whoami-name').textContent = kvm.user();

  // Scripts for a view listen for kvm:view.
  const VIEWS = ['home', 'log', 'store', 'settings', 'account'];
  const sections = VIEWS.map((name) => document.getElementById('view-' + name));
  const links = document.querySelectorAll('.nav-item[data-view]');
  const title = document.getElementById('view-title');

  const showView = () => {
    const wanted = location.hash.slice(1);
    const name = VIEWS.includes(wanted) ? wanted : 'home';
    sections.forEach((section) => { section.hidden = section.id !== 'view-' + name; });
    links.forEach((link) => {
      if (link.dataset.view === name) link.setAttribute('aria-current', 'page');
      else link.removeAttribute('aria-current');
    });
    title.textContent = document.getElementById('view-' + name).dataset.title;
    kvm.view = name;
    document.dispatchEvent(new CustomEvent('kvm:view', { detail: name }));
  };

  window.addEventListener('hashchange', showView);
  document.addEventListener('DOMContentLoaded', showView);

  const say = (text, ok) => {
    passwordMessage.textContent = text;
    passwordMessage.className = ok ? 'ok' : 'err';
  };

  passwordForm.addEventListener('submit', async (e) => {
    e.preventDefault();
    const current = document.getElementById('current-password').value;
    const next = document.getElementById('new-password').value;
    const confirm = document.getElementById('confirm-password').value;

    const r = await kvm.api('/api/password', {
      method: 'POST',
      body: new URLSearchParams({ current_password: current, new_password: next, confirm_password: confirm }),
    });
    if (!r) {
      say('Cannot reach the board.', false);
    } else if (r.ok) {
      passwordForm.reset();
      say('Password changed. Your other sessions were signed out.', true);
    } else if (r.status !== 401) {
      say(kvm.message(r.data, 'The password could not be changed.'), false);
    }
  });

  document.getElementById('signout').addEventListener('click', async () => {
    const token = sessionStorage.getItem('kvm-token');
    try {
      await fetch('/api/logout', { method: 'POST', headers: { Authorization: 'Bearer ' + token } });
    } catch (err) {
      // the board's copy of the session expires on its own
    }
    kvm.toLogin();
  });
})();
