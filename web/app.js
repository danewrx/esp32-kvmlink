(() => {
  const KEY = 'kvm-token';
  const PROTECTED = ['/ui/actions', '/ui/log', '/ui/action/'];
  const login = document.getElementById('login');
  const input = document.getElementById('token');
  const banner = document.getElementById('banner');
  const actions = document.getElementById('actions');
  const result = document.getElementById('result');

  const showLogin = () => {
    login.hidden = false;
    input.focus();
  };

  const showBanner = (text) => {
    banner.textContent = text;
    banner.hidden = false;
  };

  document.body.addEventListener('htmx:configRequest', (e) => {
    const path = e.detail.path;
    const token = sessionStorage.getItem(KEY);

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
      showLogin();
    }
  });

  document.body.addEventListener('htmx:responseError', (e) => {
    if (e.detail.xhr.status === 401) {
      sessionStorage.removeItem(KEY);
      showLogin();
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

  login.addEventListener('submit', (e) => {
    e.preventDefault();
    sessionStorage.setItem(KEY, input.value.trim());
    input.value = '';
    login.hidden = true;
    htmx.trigger(document.body, 'tokenSet');
  });

  if (!sessionStorage.getItem(KEY)) showLogin();
})();
