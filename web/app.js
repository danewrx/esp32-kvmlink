(() => {
  const TOKEN_KEY = 'kvm-token';
  const USER_KEY = 'kvm-user';
  const PROTECTED = ['/ui/actions', '/ui/log', '/ui/action/'];

  const login = document.getElementById('login');
  const loginError = document.getElementById('login-error');
  const usernameInput = document.getElementById('username');
  const passwordInput = document.getElementById('password');
  const whoami = document.getElementById('whoami');
  const whoamiName = document.getElementById('whoami-name');
  const account = document.getElementById('account');
  const passwordForm = document.getElementById('password-form');
  const passwordMessage = document.getElementById('password-message');
  const signout = document.getElementById('signout');
  const banner = document.getElementById('banner');
  const actions = document.getElementById('actions');
  const log = document.getElementById('log');
  const result = document.getElementById('result');

  const showLogin = (message) => {
    login.hidden = false;
    whoami.hidden = true;
    account.hidden = true;
    account.open = false;
    passwordForm.reset();
    passwordMessage.textContent = '';
    loginError.hidden = !message;
    loginError.textContent = message || '';
    actions.replaceChildren();
    log.replaceChildren();
    result.replaceChildren();
    usernameInput.focus();
  };

  const showSignedIn = () => {
    login.hidden = true;
    loginError.hidden = true;
    whoami.hidden = false;
    account.hidden = false;
    whoamiName.textContent = sessionStorage.getItem(USER_KEY) || '';
  };

  const clearSession = () => {
    sessionStorage.removeItem(TOKEN_KEY);
    sessionStorage.removeItem(USER_KEY);
  };

  const showBanner = (text) => {
    banner.textContent = text;
    banner.hidden = false;
  };

  document.body.addEventListener('htmx:configRequest', (e) => {
    const path = e.detail.path;
    const token = sessionStorage.getItem(TOKEN_KEY);

    if (path.startsWith('/ui/action/') && actions.dataset.keyboard === 'off') {
      e.preventDefault();
      const message = document.createElement('span');
      message.className = 'err';
      message.textContent = 'The keyboard is not connected to the KVM.';
      result.replaceChildren(message);
      return;
    }

    if (token) {
      e.detail.headers['Authorization'] = 'Bearer ' + token;
    } else if (PROTECTED.some((p) => path.startsWith(p))) {
      e.preventDefault();
    }
  });

  document.body.addEventListener('htmx:responseError', (e) => {
    if (e.detail.xhr.status === 401) {
      clearSession();
      showLogin('Your session has ended. Sign in again.');
    }
  });

  document.body.addEventListener('htmx:sendError', () => showBanner('Cannot reach the board. Retrying...'));
  document.body.addEventListener('htmx:timeout', () => showBanner('The board is not responding. Retrying...'));

  document.body.addEventListener('htmx:afterRequest', (e) => {
    if (e.detail.xhr.status > 0) banner.hidden = true;
  });

  document.body.addEventListener('htmx:afterSwap', (e) => {
    const target = e.detail.target;
    target.querySelectorAll('time[data-epoch]').forEach((t) => {
      const date = new Date(Number(t.dataset.epoch) * 1000);
      t.textContent = t.dataset.fmt === 'time' ? date.toLocaleTimeString() : date.toLocaleString();
    });

    const status = target.querySelector('[data-keyboard]');
    if (status && target.id === 'status') actions.dataset.keyboard = status.dataset.keyboard;
  });

  login.addEventListener('submit', async (e) => {
    e.preventDefault();
    const body = new URLSearchParams({ username: usernameInput.value.trim(), password: passwordInput.value });
    passwordInput.value = '';

    try {
      const response = await fetch('/api/login', { method: 'POST', body });
      if (response.ok) {
        const data = await response.json();
        sessionStorage.setItem(TOKEN_KEY, data.token);
        sessionStorage.setItem(USER_KEY, data.user);
        showSignedIn();
        htmx.trigger(document.body, 'tokenSet');
      } else if (response.status === 429) {
        const data = await response.json();
        showLogin('Too many attempts. Try again in ' + data.retryAfter + ' seconds.');
      } else {
        showLogin('Invalid username or password.');
      }
    } catch (err) {
      showLogin('Cannot reach the board.');
    }
  });

  const say = (text, ok) => {
    passwordMessage.textContent = text;
    passwordMessage.className = ok ? 'ok' : 'err';
  };

  passwordForm.addEventListener('submit', async (e) => {
    e.preventDefault();
    const current = document.getElementById('current-password').value;
    const next = document.getElementById('new-password').value;
    const confirm = document.getElementById('confirm-password').value;
    if (next !== confirm) {
      say('The two new passwords do not match.', false);
      return;
    }

    try {
      const response = await fetch('/api/password', {
        method: 'POST',
        headers: { Authorization: 'Bearer ' + sessionStorage.getItem(TOKEN_KEY) },
        body: new URLSearchParams({ current_password: current, new_password: next }),
      });
      const data = await response.json().catch(() => ({}));
      if (response.ok) {
        passwordForm.reset();
        say('Password changed. Your other sessions were signed out.', true);
      } else if (response.status === 401) {
        clearSession();
        showLogin('Your session has ended. Sign in again.');
      } else if (response.status === 429) {
        say('Too many attempts. Try again in ' + data.retryAfter + ' seconds.', false);
      } else {
        const text = data.error || 'The password could not be changed.';
        say(text.charAt(0).toUpperCase() + text.slice(1) + '.', false);
      }
    } catch (err) {
      say('Cannot reach the board.', false);
    }
  });

  signout.addEventListener('click', async () => {
    const token = sessionStorage.getItem(TOKEN_KEY);
    clearSession();
    showLogin();
    try {
      await fetch('/api/logout', { method: 'POST', headers: { Authorization: 'Bearer ' + token } });
    } catch (err) {
      // the local session is already gone; the board's copy expires on its own
    }
  });

  if (sessionStorage.getItem(TOKEN_KEY)) showSignedIn();
  else showLogin();
})();
