(() => {
  const POLL_MS = 2000;
  const REQUEST_TIMEOUT_MS = 10000;
  const VIEWS = ['loading', 'form', 'connecting', 'joined', 'claimed', 'failed', 'closed'];
  const $ = (id) => document.getElementById(id);
  const form = $('setup-form');
  const select = $('ssid');
  const manual = $('manual');
  const error = $('setup-error');
  const networkDialog = $('network-dialog');
  let setupState = null;
  let wifiConnected = false;
  let networkPhase = 'idle';
  const content = $('setup-content');
  const progressItems = [...document.querySelectorAll('[data-progress-step]')];
  const pages = [...form.querySelectorAll('[data-setup-step]')];
  const validated = {};

  let mode = null;
  let step = 'wifi';
  let view = 'loading';
  let busy = false;
  let scanning = false;
  let timer = null;
  let pollVersion = 0;
  let shownNetworks = null;
  let chosen = '';
  let usernameSeeded = false;
  let networkSignature = null;
  const reducedMotion = window.matchMedia('(prefers-reduced-motion: reduce)');
  const motionEase = 'cubic-bezier(.2, 0, 0, 1)';

  const animatePage = (direction = 1) => {
    if (reducedMotion.matches) return;
    const page = view === 'form' ? pages.find((item) => item.dataset.setupStep === step) : $('setup-' + view);
    if (!page) return;
    page.getAnimations().forEach((animation) => animation.cancel());
    page.animate([
      { opacity: 0, transform: 'translateX(' + direction * 24 + 'px) scale(.985)' },
      { opacity: 1, transform: 'translateX(0) scale(1)' },
    ], { duration: 360, easing: motionEase });
    [...page.children].filter((child) => !child.hidden && !child.classList.contains('setup-actions')).forEach((child, index) => {
      child.getAnimations().forEach((animation) => animation.cancel());
      child.animate([
        { opacity: 0, transform: 'translateY(8px)' },
        { opacity: 1, transform: 'translateY(0)' },
      ], { duration: 320, delay: Math.min(index * 35, 140), easing: motionEase, fill: 'backwards' });
    });
    page.querySelectorAll('.setup-success path').forEach((path) => {
      path.animate([{ strokeDashoffset: 32 }, { strokeDashoffset: 0 }],
        { duration: 450, delay: 180, easing: motionEase, fill: 'backwards' });
    });
  };

  const ripple = (target, x, y) => {
    if (reducedMotion.matches || target.matches(':disabled') || target.querySelector('input:disabled')) return;
    target.querySelectorAll(':scope > .setup-ripple').forEach((old) => old.remove());
    const bounds = target.getBoundingClientRect();
    const radius = Math.hypot(bounds.width, bounds.height);
    const geometry = { width: radius * 2 + 'px', height: radius * 2 + 'px', left: x - radius + 'px', top: y - radius + 'px' };
    const ink = document.createElement('span');
    ink.className = 'setup-ripple';
    ink.setAttribute('aria-hidden', 'true');
    target.append(ink);
    const animation = ink.animate([
      { ...geometry, transform: 'scale(0)', opacity: .18 },
      { ...geometry, transform: 'scale(1)', opacity: 0 },
    ], { duration: 520, easing: motionEase });
    animation.finished.then(() => ink.remove(), () => ink.remove());
  };

  content.addEventListener('pointerdown', (event) => {
    if (event.button !== 0) return;
    const target = event.target.closest('button, .setup-link-button, .setup-network-row');
    if (!target) return;
    const bounds = target.getBoundingClientRect();
    ripple(target, event.clientX - bounds.left, event.clientY - bounds.top);
  });
  content.addEventListener('keydown', (event) => {
    if (event.repeat || !['Enter', ' '].includes(event.key)) return;
    const target = event.target.closest('button, .setup-link-button, .setup-network-row');
    if (!target) return;
    const bounds = target.getBoundingClientRect();
    ripple(target, bounds.width / 2, bounds.height / 2);
  });

  const request = async (path, options = {}) => {
    const controller = new AbortController();
    const timeout = setTimeout(() => controller.abort(), REQUEST_TIMEOUT_MS);
    try {
      const response = await fetch(path, { ...options, signal: controller.signal });
      const data = response.status === 204 ? null : await response.json().catch(() => null);
      return { status: response.status, ok: response.ok, data };
    } catch (err) {
      return null;
    } finally {
      clearTimeout(timeout);
    }
  };

  const updateProgress = () => {
    const steps = mode === 'claim' ? ['account', 'review'] : ['wifi', 'account', 'review'];
    const complete = view === 'joined' || view === 'claimed';
    const current = view === 'form' ? steps.indexOf(step) : steps.length - 1;
    progressItems.forEach((item) => {
      const index = steps.indexOf(item.dataset.progressStep);
      item.querySelector('.setup-step-number').textContent = index + 1;
      item.dataset.state = complete || index < current ? 'complete' : index === current ? 'current' : 'upcoming';
      if (!complete && index === current) item.setAttribute('aria-current', 'step');
      else item.removeAttribute('aria-current');
    });
    $('setup-steps').hidden = !mode || view === 'closed';
    $('setup-progress-text').textContent = !mode || view === 'closed' ? '' : complete ? 'Setup complete' : 'Step ' + (current + 1) + ' of ' + steps.length;
  };

  const showError = (text) => {
    const changed = error.hidden || error.textContent !== text;
    error.hidden = !text;
    error.textContent = text || '';
    if (text) {
      error.focus();
      if (changed && !reducedMotion.matches) error.animate([
        { opacity: 0, transform: 'translateY(-6px)' },
        { opacity: 1, transform: 'translateY(0)' },
      ], { duration: 240, easing: motionEase });
    }
  };

  const focusPage = () => {
    const page = view === 'form' ? pages.find((item) => item.dataset.setupStep === step) : $('setup-' + view);
    page?.querySelector('h1')?.focus();
  };

  const show = (name) => {
    const changed = view !== name;
    view = name;
    VIEWS.forEach((item) => { $('setup-' + item).hidden = item !== name; });
    content.setAttribute('aria-busy', String(busy || name === 'loading' || name === 'connecting'));
    updateProgress();
    if (changed) { focusPage(); animatePage(); }
  };

  const showStep = (next) => {
    if (mode === 'claim' && next === 'wifi') next = 'account';
    const order = ['wifi', 'account', 'review'];
    const direction = order.indexOf(next) < order.indexOf(step) ? -1 : 1;
    const wasForm = view === 'form';
    const changed = step !== next;
    step = next;
    pages.forEach((page) => { page.hidden = page.dataset.setupStep !== step; });
    show('form');
    focusPage();
    if (wasForm && changed) animatePage(direction);
  };

  const lock = (value) => {
    busy = value;
    content.querySelectorAll('button, input, select').forEach((control) => {
      control.disabled = value || (mode === 'claim' && $('setup-wifi-fields').contains(control)) || (control.id === 'wifi-next' && !wifiConnected) || (networkPhase === 'connecting' && (control.matches('.setup-network-row') || control.id === 'manual-network'));
    });
    $('rescan').disabled = value || scanning || mode !== 'full' || networkPhase === 'connecting';
    content.setAttribute('aria-busy', String(value || view === 'connecting' || view === 'loading'));
  };

  const beginRequest = () => {
    clearTimeout(timer);
    pollVersion++;
    showError();
    lock(true);
  };

  const fill = (name, values) => {
    $('setup-' + name).querySelectorAll('[data-f]').forEach((el) => { el.textContent = values[el.dataset.f] || ''; });
  };

  const setMode = (next) => {
    if (mode === next) return;
    mode = next;
    document.querySelectorAll('[data-only]').forEach((el) => { el.hidden = el.dataset.only !== mode; });
    step = mode === 'claim' ? 'account' : 'wifi';
    pages.forEach((page) => { page.hidden = page.dataset.setupStep !== step; });
    lock(busy);
  };

  const renderNetworks = (state) => {
    scanning = state.scanning;
    $('rescan').setAttribute('aria-busy', String(scanning));
    $('setup-scan-status').hidden = !scanning;
    $('no-networks').hidden = scanning || state.networks.length > 0;
    $('wifi-help').textContent = state.wifiHelp || '';
    $('wifi-password-help').textContent = state.wifiPasswordHelp || '';
    const key = JSON.stringify([state.networks, scanning, chosen, state.state, state.wifiConnected]);
    if (key !== shownNetworks) {
      shownNetworks = key;
      const options = [new Option(scanning ? 'Searching for networks…' : 'Choose a network', '')];
      state.networks.forEach((network) => {
        const label = network.ssid + ' · ' + network.rssi + ' dBm' + (network.open ? ' · Open network' : '');
        options.push(new Option(label, network.ssid));
      });
      if (chosen && !options.some((option) => option.value === chosen)) options.push(new Option(chosen, chosen));
      select.replaceChildren(...options);
      select.value = chosen;
      const networks = [...state.networks];
      if (chosen && !networks.some((network) => network.ssid === chosen)) networks.push({ ssid: chosen });
      const list = $('setup-networks');
      list.replaceChildren(...networks.map((network) => {
        const row = $('tpl-setup-network').content.firstElementChild.cloneNode(true);
        row.dataset.ssid = network.ssid;
        row.dataset.open = String(network.open === true);
        const connection = network.ssid === state.ssid ? (state.wifiConnected ? 'connected' : state.state === 'connecting' ? 'connecting' : 'idle') : 'idle';
        row.dataset.connection = connection;
        row.setAttribute('aria-pressed', String(connection === 'connected'));
        row.setAttribute('aria-busy', String(connection === 'connecting'));
        row.querySelector('.setup-network-name').textContent = network.ssid;
        const metadata = [];
        if (connection === 'connecting') metadata.push('Connecting…');
        if (connection === 'connected') metadata.push('Connected');
        if (typeof network.open === 'boolean') metadata.push(network.open ? 'Open network' : 'Password protected');
        if (Number.isFinite(network.rssi)) metadata.push(network.rssi + ' dBm');
        row.querySelector('.setup-network-meta').textContent = metadata.join(' · ');
        return row;
      }));
      list.hidden = !networks.length;
      const signature = JSON.stringify(state.networks);
      if (signature !== networkSignature && !reducedMotion.matches && view === 'form' && step === 'wifi') {
        [...list.children].slice(0, 8).forEach((row, index) => row.animate([
          { opacity: 0, transform: 'translateY(10px)' },
          { opacity: 1, transform: 'translateY(0)' },
        ], { duration: 280, delay: index * 35, easing: motionEase, fill: 'backwards' }));
      }
      networkSignature = signature;
    }
    lock(busy);
  };

  const clearSecrets = () => {
    content.querySelectorAll('[data-secret]').forEach((input) => { input.value = ''; });
  };

  const apply = (state) => {
    const previousPhase = networkPhase;
    setupState = state;
    wifiConnected = !!state.wifiConnected;
    networkPhase = state.state;
    setMode(state.mode);
    if (state.ssid && ['connecting', 'wifi_connected', 'failed'].includes(state.state)) chosen = state.ssid;
    if (mode === 'full') renderNetworks(state);
    if (!usernameSeeded) {
      $('username').value = state.username || '';
      usernameSeeded = true;
    }
    if (state.state === 'idle') {
      if (!chosen && state.ssid) chosen = state.ssid;
      if (view !== 'form') showStep(step);
      if (scanning) schedulePoll();
    } else if (state.state === 'connecting' || state.state === 'wifi_connected') {
      validated.ssid = state.ssid;
      $('review-network').textContent = state.ssid;
      if (view !== 'form') showStep('wifi');
      if (previousPhase !== state.state) showError();
      lock(false);
      schedulePoll();
    } else if (state.state === 'connected') {
      const next = state.mode === 'claim' ? 'claimed' : 'joined';
      fill(next, state);
      let address = null;
      try {
        const url = new URL(state.url);
        if (url.protocol === 'http:' || url.protocol === 'https:') address = url.href;
      } catch (err) {
        address = null;
      }
      document.querySelectorAll('[data-dashboard-link]').forEach((link) => {
        link.hidden = !address;
        if (address) link.href = address;
        else link.removeAttribute('href');
      });
      $('claimed-address').hidden = !address;
      $('claimed-no-address').hidden = !!address;
      clearSecrets();
      showError();
      show(next);
    } else {
      wifiConnected = false;
      showStep('wifi');
      showError('Could not connect to ' + state.ssid + ': ' + state.reason);
      lock(false);
    }
  };

  const poll = async () => {
    if (busy) { schedulePoll(); return; }
    clearTimeout(timer);
    const version = ++pollVersion;
    const result = await request('/setup/api/state');
    if (busy || version !== pollVersion) return;
    if (!result || (result.ok && !result.data)) {
      if (view !== 'connecting') showError('Cannot reach the KVM. Check you are still on the setup network.');
      schedulePoll();
    } else if (result.status === 404) {
      show('closed');
      showError(result.data?.message || 'Setup is closed.');
    } else if (result.ok) {
      if (view === 'loading') showError();
      apply(result.data);
    } else {
      showError(result.data?.message || 'The setup state could not be loaded.');
      schedulePoll();
    }
  };

  function schedulePoll() {
    clearTimeout(timer);
    timer = setTimeout(poll, POLL_MS);
  }

  const handleError = (result) => {
    if (result?.status === 404) show('closed');
    else if (result?.data?.step && ['wifi', 'account'].includes(result.data.step)) showStep(result.data.step);
    showError(result ? result.data?.message || 'The settings could not be saved.' : 'Cannot reach the KVM. Check you are still on the setup network.');
    if (scanning || networkPhase === 'wifi_connected' || !result || result.status === 409 || result.status >= 500) schedulePoll();
  };

  const openNetworkDialog = (ssid = '') => {
    $('network-dialog-error').hidden = true;
    $('network-dialog-name').textContent = ssid;
    $('network-name-field').hidden = !!ssid;
    $('wifi-password-help').hidden = !!ssid;
    manual.value = ssid;
    $('password').value = '';
    $('password').type = 'password';
    const toggle = networkDialog.querySelector('[data-password]');
    toggle.setAttribute('aria-label', 'Show password');
    toggle.setAttribute('aria-pressed', 'false');
    networkDialog.showModal();
    (ssid ? $('password') : manual).focus();
  };

  const connectNetwork = async (ssid, password) => {
    if (busy || networkPhase === 'connecting') return;
    beginRequest();
    const result = await request('/setup/api/connect', { method: 'POST', body: new URLSearchParams({ ssid, password }) });
    lock(false);
    if (result && !result.ok) {
      if (networkDialog.open && result.status === 400) {
        $('network-dialog-error').textContent = result.data?.message || 'The network details could not be accepted.';
        $('network-dialog-error').hidden = false;
      } else {
        if (networkDialog.open) networkDialog.close();
        handleError(result);
      }
      return;
    }
    chosen = ssid;
    if (![...select.options].some((option) => option.value === ssid)) select.add(new Option(ssid, ssid));
    select.value = ssid;
    if (networkDialog.open) networkDialog.close();
    apply({ ...setupState, state: 'connecting', ssid, wifiConnected: false, reason: '' });
    poll();
  };

  $('setup-networks').addEventListener('click', (event) => {
    const row = event.target.closest('button[data-ssid]');
    if (!row || busy || networkPhase === 'connecting' || row.dataset.connection === 'connected') return;
    if (row.dataset.open === 'true') connectNetwork(row.dataset.ssid, '');
    else openNetworkDialog(row.dataset.ssid);
  });
  $('manual-network').addEventListener('click', () => openNetworkDialog());
  $('network-dialog-close').addEventListener('click', () => networkDialog.close());
  networkDialog.addEventListener('close', () => { $('password').value = ''; manual.value = ''; });
  $('network-form').addEventListener('submit', (event) => {
    event.preventDefault();
    connectNetwork(manual.value, $('password').value);
  });

  content.addEventListener('click', (event) => {
    const back = event.target.closest('button[data-go-step]');
    if (back && !busy) { showError(); showStep(back.dataset.goStep); }
    const toggle = event.target.closest('button[data-password]');
    if (toggle && !busy) {
      const input = $(toggle.dataset.password);
      const visible = input.type === 'password';
      input.type = visible ? 'text' : 'password';
      toggle.setAttribute('aria-label', visible ? 'Hide password' : 'Show password');
      toggle.setAttribute('aria-pressed', String(visible));
    }
  });

  form.addEventListener('submit', async (event) => {
    event.preventDefault();
    if (busy || !mode) return;
    const current = step;
    if (current === 'wifi') {
      if (wifiConnected) showStep('account');
      return;
    }
    const body = new URLSearchParams(new FormData(form));
    body.set('step', current);
    beginRequest();
    const result = await request('/setup/api/' + (current === 'review' ? 'save' : 'validate'), { method: 'POST', body });
    lock(false);
    if (!result || !result.ok || (current !== 'review' && !result.data)) {
      handleError(result);
      return;
    }
    if (current === 'review') {
      fill('connecting', { ssid: validated.ssid || '' });
      show('loading');
      poll();
      return;
    }
    Object.assign(validated, result.data);
    $('review-network').textContent = validated.ssid || '';
    $('review-username').textContent = validated.username || '';
    showStep(current === 'wifi' ? 'account' : 'review');
    if (scanning || networkPhase === 'wifi_connected') schedulePoll();
  });

  $('rescan').addEventListener('click', async () => {
    if (busy || scanning) return;
    beginRequest();
    const result = await request('/setup/api/scan', { method: 'POST' });
    lock(false);
    if (!result || !result.ok) { handleError(result); return; }
    shownNetworks = null;
    poll();
  });

  $('retry').addEventListener('click', async () => {
    if (busy) return;
    beginRequest();
    const result = await request('/setup/api/retry', { method: 'POST' });
    lock(false);
    if (!result || !result.ok) { handleError(result); return; }
    showStep(mode === 'full' ? 'wifi' : 'account');
    poll();
  });

  poll();
})();
