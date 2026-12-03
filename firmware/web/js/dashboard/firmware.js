(() => {
  const kvm = window.kvm;
  const $ = (id) => document.getElementById(id);
  const check = $('firmware-check');
  const install = $('firmware-install');
  const auto = $('firmware-automatic');
  const dialog = $('firmware-confirm');
  const status = $('firmware-status');
  const progress = $('firmware-progress');
  const base = '/api/firmware';
  let timer;
  let update;
  let requestedVersion;
  let requesting = false;

  const active = () => ['checking', 'installing', 'restarting'].includes(update?.state);
  const render = () => {
    if (update) {
      $('firmware-version').textContent = update.currentVersion;
      $('firmware-automatic-row').hidden = !update.configured;
      install.hidden = !update.availableVersion;
      auto.setAttribute('aria-checked', String(update.automatic));
      progress.hidden = update.state !== 'installing';
      progress.value = update.progress;
      status.textContent = update.message || ({ checking: 'Checking the release…', installing: 'Downloading and verifying the update…' }[update.state] || '');
      if (update.state === 'available' && update.availableVersion) status.textContent += ' Version ' + update.availableVersion + '.';
    }
    check.disabled = !update?.configured || requesting || active();
    install.disabled = !update?.configured || requesting || active();
    auto.disabled = !update?.configured || requesting || active();
  };

  const request = async (path = '', options = {}) => {
    if (!kvm.admin || requesting) return;
    clearTimeout(timer);
    requesting = true;
    render();
    let result;
    try {
      result = await kvm.api(base + path, { background: true, timeoutMs: 5000, ...options });
      if (result?.ok) update = result.data;
    } finally {
      requesting = false;
      render();
      if (!result?.ok && result?.status !== 401) {
        if (!update) $('firmware-version').textContent = 'Unavailable';
        status.textContent = active() && update.state === 'restarting' ? 'Waiting for the board to come back online…' :
          kvm.message(result?.data, 'Cannot reach the board.');
      }
      if (result?.status !== 401 && kvm.view === 'settings') timer = setTimeout(() => request(), active() ? 1500 : 15000);
    }
  };

  check.addEventListener('click', () => request('/check', { method: 'POST' }));
  install.addEventListener('click', () => {
    requestedVersion = update.availableVersion;
    $('firmware-confirm-text').textContent = `Install version ${requestedVersion}? The KVM will briefly go offline while it restarts.`;
    dialog.returnValue = '';
    dialog.showModal();
  });
  dialog.addEventListener('close', () => {
    if (dialog.returnValue === 'install') {
      request('/install', { method: 'POST', body: new URLSearchParams({ version: requestedVersion }) });
    }
  });
  auto.addEventListener('click', () => request('/automatic', {
    method: 'PUT', body: new URLSearchParams({ enabled: String(!update.automatic) }),
  }));
  document.addEventListener('kvm:view', (event) => {
    if (event.detail === 'settings') request();
    else { clearTimeout(timer); dialog.close(); }
  });
})();
