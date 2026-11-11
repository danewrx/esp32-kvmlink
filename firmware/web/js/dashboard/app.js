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
  const passwordSuccess = document.getElementById('password-success');

  document.getElementById('change-password').addEventListener('click', () => {
    passwordMessage.textContent = '';
    passwordSuccess.textContent = '';
    passwordDialog.showModal();
    document.getElementById('current-password').focus();
  });
  document.getElementById('close-password-dialog').addEventListener('click', () => passwordDialog.close());
  passwordDialog.addEventListener('close', () => {
    passwordForm.reset();
    passwordForm.querySelectorAll('[data-password]').forEach((button) => {
      document.getElementById(button.dataset.password).type = 'password';
      button.setAttribute('aria-pressed', 'false');
      button.setAttribute('aria-label', 'Show password');
    });
  });
  passwordForm.addEventListener('click', (event) => {
    const button = event.target.closest('[data-password]');
    if (!button) return;
    const input = document.getElementById(button.dataset.password);
    const visible = input.type === 'password';
    input.type = visible ? 'text' : 'password';
    button.setAttribute('aria-pressed', String(visible));
    button.setAttribute('aria-label', visible ? 'Hide password' : 'Show password');
  });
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
  const navigation = document.querySelector('.sidebar');
  const more = document.getElementById('nav-more');
  const overflow = document.getElementById('nav-overflow');
  const overflowList = overflow.querySelector('ul');
  const navigationItems = [...navigation.querySelectorAll(':scope > .nav-group > ul > li, :scope > ul > li')];
  const originalLists = navigationItems.map((item) => item.parentElement);
  const mobileNavigation = matchMedia('(max-width: 40rem)');
  const closeOverflow = () => overflow.hidePopover();
  const updateMore = () => {
    more.toggleAttribute('data-current', !!overflow.querySelector('[aria-current="page"]'));
  };
  const arrangeNavigation = () => {
    const slots = Math.max(3, Math.floor((navigation.clientWidth - 12) / 76));
    const visible = mobileNavigation.matches && slots < navigationItems.length ? slots - 1 : navigationItems.length;
    navigationItems.forEach((item, index) => {
      const target = index < visible ? originalLists[index] : overflowList;
      target.append(item);
    });
    more.hidden = visible === navigationItems.length;
    if (more.hidden) closeOverflow();
    updateMore();
  };
  overflow.addEventListener('toggle', () => more.setAttribute('aria-expanded', String(overflow.matches(':popover-open'))));
  overflow.addEventListener('click', (event) => {
    if (event.target.closest('.nav-item')) closeOverflow();
  });
  document.addEventListener('kvm:view', () => { closeOverflow(); updateMore(); });
  new ResizeObserver(arrangeNavigation).observe(navigation);
  mobileNavigation.addEventListener('change', arrangeNavigation);
  arrangeNavigation();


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
      passwordDialog.close();
      passwordSuccess.textContent = 'Password changed. Your other sessions were signed out.';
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
