(() => {
  const KEY = 'kvm-token';
  const PROTECTED = ['/ui/log', '/ui/action/'];
  const login = document.getElementById('login');
  const input = document.getElementById('token');

  const showLogin = () => {
    login.hidden = false;
    input.focus();
  };

  document.body.addEventListener('htmx:configRequest', (e) => {
    const token = sessionStorage.getItem(KEY);
    if (token) {
      e.detail.headers['Authorization'] = 'Bearer ' + token;
    } else if (PROTECTED.some((p) => e.detail.path.startsWith(p))) {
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

  document.body.addEventListener('htmx:afterSwap', (e) => {
    e.detail.target.querySelectorAll('time[data-epoch]').forEach((t) => {
      t.textContent = new Date(Number(t.dataset.epoch) * 1000).toLocaleString();
    });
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
