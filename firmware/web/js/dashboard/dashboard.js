(() => {
  if (!window.kvm.signedIn()) return;

  const { api, tpl, fill } = window.kvm;

  const STATUS_POLL_MS = 10000;
  const LOG_POLL_MS = 5000;
  const WIFI_HISTORY_MS = 10 * 60 * 1000;
  const WIFI_HISTORY_LIMIT = Math.ceil(WIFI_HISTORY_MS / STATUS_POLL_MS) + 1;

  const statusEl = document.getElementById('status');
  const keyboardPill = document.getElementById('pill-keyboard');
  const kvmPill = document.getElementById('pill-kvm');
  const actionsEl = document.getElementById('actions');
  const logEl = document.getElementById('log');
  const resultEl = document.getElementById('result');
  const wifiValue = document.getElementById('wifi-signal-value');
  const wifiLine = document.getElementById('wifi-chart-line');
  const wifiArea = document.getElementById('wifi-chart-area');
  const wifiPoint = document.getElementById('wifi-chart-point');
  const wifiHistory = [];
  const logSearch = document.getElementById('log-search');
  const logResultFilter = document.getElementById('log-result-filter');
  const logIdentityFilter = document.getElementById('log-identity-filter');
  const logRefresh = document.getElementById('log-refresh');
  const logPause = document.getElementById('log-pause');
  const logMessage = document.getElementById('log-message');
  let logEntries = [];
  let logLoaded = false;
  let logLoading = false;
  let logPaused = false;

  const show = (text, className) => {
    const message = document.createElement('span');
    message.className = className;
    message.textContent = text;
    resultEl.replaceChildren(message);
  };

  const recordWifiSignal = (rssi) => {
    const now = Date.now();
    const value = Number.isFinite(rssi) && rssi < 0 ? rssi : null;
    wifiHistory.push({ time: now, value });
    while (wifiHistory.length > WIFI_HISTORY_LIMIT || wifiHistory[0].time < now - WIFI_HISTORY_MS) wifiHistory.shift();
    const readings = wifiHistory.filter((sample) => sample.value !== null).map((sample) => sample.value);
    const high = Math.max(-30, ...readings.map((reading) => Math.ceil(reading / 10) * 10));
    const low = Math.min(-100, ...readings.map((reading) => Math.floor(reading / 10) * 10));
    document.getElementById('wifi-axis-high').textContent = high;
    document.getElementById('wifi-axis-mid').textContent = (high + low) / 2;
    document.getElementById('wifi-axis-low').textContent = low;
    wifiValue.textContent = value === null ? 'Unavailable' : value + ' dBm';
    document.getElementById('wifi-chart-empty').hidden = readings.length > 0;

    let line = '';
    let area = '';
    let segment = [];
    const finishSegment = () => {
      if (!segment.length) return;
      const path = 'M' + segment.map((point) => point.x + ',' + point.y).join('L');
      line += path;
      area += path + 'L' + segment[segment.length - 1].x + ',108L' + segment[0].x + ',108Z';
      segment = [];
    };
    wifiHistory.forEach((sample, index) => {
      if (index && sample.time - wifiHistory[index - 1].time > STATUS_POLL_MS * 2) finishSegment();
      if (sample.value === null) { finishSegment(); return; }
      const x = 30 + (sample.time - (now - WIFI_HISTORY_MS)) / WIFI_HISTORY_MS * 206;
      const y = 8 + (high - sample.value) / (high - low) * 100;
      segment.push({ x, y });
      if (index === wifiHistory.length - 1) {
        wifiPoint.setAttribute('cx', x);
        wifiPoint.setAttribute('cy', y);
      }
    });
    finishSegment();
    wifiLine.setAttribute('d', line);
    wifiArea.setAttribute('d', area);
    wifiPoint.setAttribute('visibility', value === null ? 'hidden' : 'visible');
  };

  let statusLoading = false;
  const refreshStatus = async (background = false) => {
    if (statusLoading) return;
    statusLoading = true;
    try {
      const r = await api('/health', { background });
      if (!r || !r.ok) { recordWifiSignal(null); return; }
      const d = r.data;
      recordWifiSignal(d.rssi);
      const node = fill(tpl('tpl-status'), {
        keyboard: d.keyboard ? 'Connected' : 'Not connected',
        ip: d.ip,
        uptime: window.kvm.uptime(d.uptime),
        kvm: d.kvm.name,
        version: d.version,
      });
      node.querySelector('.status-connection').dataset.connected = String(d.keyboard);
      statusEl.replaceChildren(node);


      keyboardPill.classList.toggle('on', d.keyboard);
      keyboardPill.querySelector('[data-f="keyboard"]').textContent = d.keyboard ? 'Keyboard connected' : 'Keyboard not connected';
      kvmPill.textContent = d.kvm.name;
      actionsEl.dataset.keyboard = d.keyboard ? 'on' : 'off';
    } finally {
      statusLoading = false;
    }
  };

  const refreshActions = async () => {
    const r = await api('/actions');
    if (!r || !r.ok) return;

    const groups = new Map();
    r.data.forEach((a) => {
      if (!groups.has(a.group)) groups.set(a.group, []);
      groups.get(a.group).push(a);
    });

    const sections = [];
    groups.forEach((list, name) => {
      const section = fill(tpl('tpl-action-group'), { name, count: list.length });
      section.querySelector('.action-count').setAttribute('aria-label', list.length + ' actions');
      list.forEach((a) => {
        const button = fill(tpl('tpl-action'), { label: a.label });
        button.dataset.id = a.id;
        if (a.confirm) button.dataset.confirm = a.confirm;
        const small = button.querySelector('small');
        small.hidden = !a.last;
        if (a.last) small.textContent = 'Last ' + (a.last.epoch ? window.kvm.when(a.last.epoch, 'time') : 'up ' + window.kvm.uptime(a.last.uptime));
        section.querySelector('.action-grid').append(button);
      });
      sections.push(section);
    });
    actionsEl.replaceChildren(...sections);
  };

  const renderLog = () => {
    const terms = logSearch.value.trim().toLocaleLowerCase().split(/\s+/).filter(Boolean);
    const entries = logEntries.filter((entry) => {
      if (logResultFilter.value === 'success' && !entry.ok) return false;
      if (logResultFilter.value === 'failed' && entry.ok) return false;
      if (logIdentityFilter.value && entry.whoType !== logIdentityFilter.value) return false;
      const text = [entry.client, entry.whoText, entry.who, entry.action, entry.status, entry.result].join(' ').toLocaleLowerCase();
      return terms.every((term) => text.includes(term));
    });
    const visibleCount = document.getElementById('log-visible-count');
    const totalCount = document.getElementById('log-total-count');
    if (visibleCount.textContent !== String(entries.length)) visibleCount.textContent = entries.length;
    if (totalCount.textContent !== String(logEntries.length)) totalCount.textContent = logEntries.length;
    document.getElementById('log-clear-filters').hidden = !terms.length && !logResultFilter.value && !logIdentityFilter.value;
    document.getElementById('log-empty').hidden = !logLoaded || logEntries.length > 0;
    document.getElementById('log-no-matches').hidden = !logLoaded || !logEntries.length || entries.length > 0;
    const previous = logEl.querySelector('.table-wrap');
    const hadFocus = previous === document.activeElement;
    const scrollTop = previous?.scrollTop || 0;
    const scrollLeft = previous?.scrollLeft || 0;
    if (!entries.length) { logEl.replaceChildren(); return; }
    const table = tpl('tpl-log');
    const body = table.querySelector('tbody');
    entries.forEach((e) => {
      const row = fill(tpl('tpl-log-row'), {
        time: e.last ? window.kvm.when(e.last, 'time') : 'up ' + window.kvm.uptime(e.uptime),
        date: e.last ? window.kvm.when(e.last, 'date') : '',
        client: e.client,
        who: e.whoText,
        action: e.action || '-',
        status: e.status,
        count: e.count,
        result: e.result,
        took: e.ms + ' ms',
      });
      row.dataset.ok = String(e.ok);
      row.querySelector('.log-repeat').hidden = e.count <= 1;
      row.querySelector('[data-f="date"]').hidden = !e.last;
      if (e.last) row.querySelector('time').dateTime = new Date(e.last * 1000).toISOString();
      body.append(row);
    });
    logEl.replaceChildren(table);
    if (hadFocus) table.focus({ preventScroll: true });
    table.scrollTop = scrollTop;
    table.scrollLeft = scrollLeft;
  };

  const refreshLog = async (background = false) => {
    if (logLoading) return;
    logLoading = true;
    logRefresh.disabled = true;
    logEl.setAttribute('aria-busy', 'true');
    try {
      const r = await api('/log?limit=100', { background });
      if (r?.status === 401) return;
      if (!r || !r.ok) {
        logMessage.textContent = r ? window.kvm.message(r.data, 'The log could not be loaded.') : 'Cannot reach the board.';
        logMessage.hidden = false;
        return;
      }
      logMessage.hidden = true;
      logEntries = r.data.entries;
      logLoaded = true;
      renderLog();
    } finally {
      logLoading = false;
      logRefresh.disabled = false;
      logEl.setAttribute('aria-busy', 'false');
    }
  };

  document.getElementById('log-filters').addEventListener('submit', (event) => event.preventDefault());
  logSearch.addEventListener('input', renderLog);
  logResultFilter.addEventListener('change', renderLog);
  logIdentityFilter.addEventListener('change', renderLog);
  document.getElementById('log-clear-filters').addEventListener('click', () => {
    logSearch.value = '';
    logResultFilter.value = '';
    logIdentityFilter.value = '';
    renderLog();
    logSearch.focus();
  });
  logRefresh.addEventListener('click', () => refreshLog());
  logPause.addEventListener('click', () => {
    logPaused = !logPaused;
    logPause.setAttribute('aria-pressed', String(logPaused));
    document.getElementById('log-live').dataset.paused = String(logPaused);
    [logPause, document.getElementById('log-live')].forEach((node) => {
      node.querySelector('[data-running]').hidden = logPaused;
      node.querySelector('[data-paused]').hidden = !logPaused;
    });
    if (!logPaused) refreshLog();
  });

  actionsEl.addEventListener('click', async (e) => {
    const button = e.target.closest('button[data-id]');
    if (!button) return;

    if (button.dataset.confirm && !window.confirm(button.dataset.confirm)) return;

    const buttons = actionsEl.querySelectorAll('button');
    buttons.forEach((b) => { b.disabled = true; });
    button.setAttribute('aria-busy', 'true');
    const r = await api('/action/' + encodeURIComponent(button.dataset.id), { method: 'POST', timeoutMs: 45000 });
    button.removeAttribute('aria-busy');
    buttons.forEach((b) => { b.disabled = false; });

    if (!r || r.status === 401) return;
    show(window.kvm.message(r.data, 'The action failed'), r.ok ? 'ok' : 'err');
    refreshActions();
    if (window.kvm.view === 'log' && !logPaused) refreshLog();
  });

  document.addEventListener('kvm:view', (e) => {
    if (e.detail === 'home') refreshActions();
    if (e.detail === 'log' && !logPaused) refreshLog();
  });

  refreshStatus();
  setInterval(() => { if (!document.hidden) refreshStatus(true); }, STATUS_POLL_MS);
  setInterval(() => {
    if (!document.hidden && window.kvm.view === 'log' && !logPaused) refreshLog(true);
  }, LOG_POLL_MS);
})();
