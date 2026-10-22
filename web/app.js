(() => {
  const TOKEN_KEY = 'kvm-token';
  const USER_KEY = 'kvm-user';
  const TIMEOUT_MS = 20000;

  const login = document.getElementById('login');
  const loginError = document.getElementById('login-error');
  const usernameInput = document.getElementById('username');
  const passwordInput = document.getElementById('password');
  const whoami = document.getElementById('whoami');
  const whoamiName = document.getElementById('whoami-name');
  const account = document.getElementById('account');
  const passwordForm = document.getElementById('password-form');
  const passwordMessage = document.getElementById('password-message');
  const keysPanel = document.getElementById('keys-panel');
  const signout = document.getElementById('signout');
  const banner = document.getElementById('banner');

  const kvm = {};
  window.kvm = kvm;

  kvm.signedIn = () => !!sessionStorage.getItem(TOKEN_KEY);

  const emit = (name) => document.dispatchEvent(new CustomEvent(name));

  const showBanner = (text) => {
    banner.textContent = text;
    banner.hidden = false;
  };

  const clearSession = () => {
    sessionStorage.removeItem(TOKEN_KEY);
    sessionStorage.removeItem(USER_KEY);
  };

  const showLogin = (message) => {
    login.hidden = false;
    whoami.hidden = true;
    account.hidden = true;
    account.open = false;
    keysPanel.hidden = true;
    keysPanel.open = false;
    passwordForm.reset();
    passwordMessage.textContent = '';
    loginError.hidden = !message;
    loginError.textContent = message || '';
    emit('kvm:signout');
    usernameInput.focus();
  };

  const showSignedIn = () => {
    login.hidden = true;
    loginError.hidden = true;
    whoami.hidden = false;
    account.hidden = false;
    keysPanel.hidden = false;
    whoamiName.textContent = sessionStorage.getItem(USER_KEY) || '';
  };

  // Resolves to { status, ok, data }, or null when the board cannot be reached.
  // A 401 on a signed-in request ends the session. Pass { anonymous: true } to skip both.
  kvm.api = async (path, options = {}) => {
    const token = options.anonymous ? null : sessionStorage.getItem(TOKEN_KEY);
    const headers = token ? { Authorization: 'Bearer ' + token } : {};
    const controller = new AbortController();
    const timer = setTimeout(() => controller.abort(), TIMEOUT_MS);
    try {
      const response = await fetch(path, { method: options.method || 'GET', headers, body: options.body, signal: controller.signal });
      banner.hidden = true;
      const data = response.status === 204 ? null : await response.json().catch(() => null);
      if (response.status === 401 && token) {
        clearSession();
        showLogin('Your session has ended. Sign in again.');
      }
      return { status: response.status, ok: response.ok, data };
    } catch (err) {
      showBanner(err.name === 'AbortError' ? 'The board is not responding. Retrying...' : 'Cannot reach the board. Retrying...');
      return null;
    } finally {
      clearTimeout(timer);
    }
  };

  kvm.tpl = (id) => document.getElementById(id).content.firstElementChild.cloneNode(true);

  kvm.fill = (node, values) => {
    node.querySelectorAll('[data-f]').forEach((el) => {
      if (el.dataset.f in values) el.textContent = values[el.dataset.f];
    });
    return node;
  };

  kvm.when = (epoch, kind) => {
    const date = new Date(epoch * 1000);
    if (kind === 'time') return date.toLocaleTimeString();
    if (kind === 'date') return date.toLocaleDateString();
    return date.toLocaleString();
  };

  kvm.uptime = (seconds) => {
    const d = Math.floor(seconds / 86400);
    const h = Math.floor(seconds / 3600) % 24;
    const m = Math.floor(seconds / 60) % 60;
    if (d) return d + 'd ' + h + 'h ' + m + 'm';
    if (h) return h + 'h ' + m + 'm';
    return m + 'm ' + (seconds % 60) + 's';
  };

  kvm.errorText = (data, fallback) => {
    const text = data && data.error;
    if (!text) return fallback;
    const sentence = text.charAt(0).toUpperCase() + text.slice(1);
    return /[.!?]$/.test(sentence) ? sentence : sentence + '.';
  };

  login.addEventListener('submit', async (e) => {
    e.preventDefault();
    const body = new URLSearchParams({ username: usernameInput.value.trim(), password: passwordInput.value });
    passwordInput.value = '';

    const r = await kvm.api('/api/login', { method: 'POST', body, anonymous: true });
    if (!r) {
      showLogin('Cannot reach the board.');
    } else if (r.ok) {
      sessionStorage.setItem(TOKEN_KEY, r.data.token);
      sessionStorage.setItem(USER_KEY, r.data.user);
      showSignedIn();
      emit('kvm:signin');
    } else if (r.status === 429) {
      showLogin('Too many attempts. Try again in ' + r.data.retryAfter + ' seconds.');
    } else {
      showLogin(kvm.errorText(r.data, 'Invalid username or password.'));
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

    const r = await kvm.api('/api/password', { method: 'POST', body: new URLSearchParams({ current_password: current, new_password: next }) });
    if (!r) {
      say('Cannot reach the board.', false);
    } else if (r.ok) {
      passwordForm.reset();
      say('Password changed. Your other sessions were signed out.', true);
    } else if (r.status === 429) {
      say('Too many attempts. Try again in ' + r.data.retryAfter + ' seconds.', false);
    } else if (r.status !== 401) {
      say(kvm.errorText(r.data, 'The password could not be changed.'), false);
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

  if (kvm.signedIn()) showSignedIn();
  else showLogin();
})();
