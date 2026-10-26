(() => {
  const POLL_MS = 2000;
  const VIEWS = ['form', 'connecting', 'joined', 'claimed', 'failed'];

  const $ = (id) => document.getElementById(id);
  const form = $('setup-form');
  const select = $('ssid');
  const error = $('setup-error');

  let mode = null;
  let busy = false;
  let timer = null;
  let shownNetworks = null;
  let chosen = '';

  const request = async (path, options = {}) => {
    try {
      const response = await fetch(path, options);
      const data = response.status === 204 ? null : await response.json().catch(() => null);
      return { status: response.status, ok: response.ok, data };
    } catch (err) {
      return null;
    }
  };

  const show = (name) => {
    VIEWS.forEach((view) => { $(view === 'form' ? 'setup-form' : 'setup-' + view).hidden = view !== name; });
    $('setup-loading').hidden = true;
  };

  const fill = (name, values) => {
    $('setup-' + name).querySelectorAll('[data-f]').forEach((el) => { el.textContent = values[el.dataset.f] || ''; });
  };

  const showError = (text) => {
    error.hidden = !text;
    error.textContent = text || '';
  };

  const setMode = (next) => {
    if (mode === next) return;
    mode = next;
    document.querySelectorAll('[data-only]').forEach((el) => { el.hidden = el.dataset.only !== mode; });
    $('ssid').disabled = mode !== 'full';
  };

  const renderNetworks = (state) => {
    const key = JSON.stringify([state.networks, state.scanning]);
    if (key === shownNetworks) return;
    shownNetworks = key;

    select.replaceChildren();
    if (state.scanning && !state.networks.length) {
      select.append(new Option('Scanning...', ''));
    }
    state.networks.forEach((n) => {
      const label = n.ssid + (n.open ? ' (open) ' : ' ') + n.rssi + ' dBm';
      select.append(new Option(label, n.ssid));
    });
    if ([...select.options].some((o) => o.value === chosen)) select.value = chosen;
    $('no-networks').hidden = state.scanning || state.networks.length > 0;
  };

  const apply = (state) => {
    setMode(state.mode);
    if (!$('username').value) $('username').value = state.username;
    let again = false;

    if (state.state === 'idle') {
      show('form');
      renderNetworks(state);
      again = state.scanning;
    } else if (state.state === 'connecting') {
      fill('connecting', state);
      show('connecting');
      again = true;
    } else if (state.state === 'connected') {
      const view = state.mode === 'claim' ? 'claimed' : 'joined';
      fill(view, state);
      if (view === 'claimed') {
        $('claimed-address').hidden = !state.url;
        $('claimed-no-address').hidden = !!state.url;
      }
      show(view);
    } else {
      fill('failed', state);
      show('failed');
    }

    clearTimeout(timer);
    if (again) timer = setTimeout(poll, POLL_MS);
  };

  const poll = async () => {
    const result = await request('/setup/api/state');
    if (busy) return;
    if (!result) {
      clearTimeout(timer);
      timer = setTimeout(poll, POLL_MS);
    } else if (result.status === 404) {
      showError((result.data && result.data.message) || 'Setup is closed.');
      show('');
    } else if (result.ok) {
      apply(result.data);
    }
  };

  select.addEventListener('change', () => { chosen = select.value; });

  form.addEventListener('submit', async (e) => {
    e.preventDefault();
    showError();
    busy = true;
    const result = await request('/setup/api/save', { method: 'POST', body: new URLSearchParams(new FormData(form)) });
    busy = false;
    if (!result) {
      showError('Cannot reach the KVM. Check you are still on the setup network.');
    } else if (!result.ok) {
      showError((result.data && result.data.message) || 'The settings could not be saved.');
    } else {
      poll();
    }
  });

  $('rescan').addEventListener('click', async (e) => {
    e.preventDefault();
    shownNetworks = null;
    await request('/setup/api/scan', { method: 'POST' });
    poll();
  });

  $('retry').addEventListener('click', async (e) => {
    e.preventDefault();
    await request('/setup/api/retry', { method: 'POST' });
    poll();
  });

  poll();
})();
