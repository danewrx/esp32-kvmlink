(() => {
  const TOKEN_KEY = 'kvm-token';
  const USER_KEY = 'kvm-user';
  const TIMEOUT_MS = 20000;

  const banner = document.getElementById('banner');

  const kvm = {};
  window.kvm = kvm;

  const startup = document.getElementById('startup-loading');
  const progress = document.getElementById('page-loading');
  const shell = document.querySelector('.shell');
  let foregroundRequests = 0;
  let startupReady = false;
  let startupFinished = !startup;
  const updateLoading = () => {
    if (startupReady && foregroundRequests === 0) startupFinished = true;
    if (startup) startup.hidden = startupFinished;
    if (shell) shell.inert = !startupFinished;
    if (progress) progress.hidden = !startupFinished || foregroundRequests === 0;
  };
  kvm.finishStartup = (force = false) => {
    startupReady = true;
    if (force) startupFinished = true;
    updateLoading();
  };
  updateLoading();


  kvm.signedIn = () => !!sessionStorage.getItem(TOKEN_KEY);
  kvm.user = () => sessionStorage.getItem(USER_KEY) || '';

  kvm.startSession = (token, user) => {
    sessionStorage.setItem(TOKEN_KEY, token);
    sessionStorage.setItem(USER_KEY, user);
  };

  kvm.endSession = () => {
    sessionStorage.removeItem(TOKEN_KEY);
    sessionStorage.removeItem(USER_KEY);
  };

  kvm.navigate = (url) => location.replace(url);

  kvm.toLogin = (reason) => {
    kvm.endSession();
    kvm.navigate('/login' + (reason ? '?reason=' + reason : ''));
  };

  kvm.toDashboard = () => kvm.navigate('/');

  const showBanner = (text) => {
    banner.textContent = text;
    banner.hidden = false;
  };

  // Resolves to { status, ok, data }, or null when the board cannot be reached.
  // A 401 on a signed-in request ends the session. Pass { anonymous: true } to skip both.
  kvm.api = async (path, options = {}) => {
    if (!options.background) { foregroundRequests++; updateLoading(); }
    const token = options.anonymous ? null : sessionStorage.getItem(TOKEN_KEY);
    const headers = token ? { Authorization: 'Bearer ' + token } : {};
    const controller = new AbortController();
    const timer = setTimeout(() => controller.abort(), options.timeoutMs || TIMEOUT_MS);
    try {
      const response = await fetch(path, { method: options.method || 'GET', headers, body: options.body, signal: controller.signal });
      banner.hidden = true;
      const data = response.status === 204 ? null : await response.json().catch(() => null);
      if (response.status === 401 && token) kvm.toLogin('expired');
      return { status: response.status, ok: response.ok, data };
    } catch (err) {
      showBanner(err.name === 'AbortError' ? 'The board is not responding. Retrying...' : 'Cannot reach the board. Retrying...');
      return null;
    } finally {
      clearTimeout(timer);
      if (!options.background) { foregroundRequests--; updateLoading(); }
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

  kvm.message = (data, fallback) => (data && data.message) || fallback;
})();
