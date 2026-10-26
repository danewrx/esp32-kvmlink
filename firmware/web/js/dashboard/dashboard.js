(() => {
  if (!window.kvm.signedIn()) return;

  const { api, tpl, fill } = window.kvm;

  const LOG_ROWS = 30;
  const STATUS_POLL_MS = 10000;
  const LOG_POLL_MS = 5000;

  const statusEl = document.getElementById('status');
  const keyboardPill = document.getElementById('pill-keyboard');
  const kvmPill = document.getElementById('pill-kvm');
  const actionsEl = document.getElementById('actions');
  const logEl = document.getElementById('log');
  const resultEl = document.getElementById('result');

  const show = (text, className) => {
    const message = document.createElement('span');
    message.className = className;
    message.textContent = text;
    resultEl.replaceChildren(message);
  };

  const refreshStatus = async () => {
    const r = await api('/health');
    if (!r || !r.ok) return;
    const d = r.data;
    const node = fill(tpl('tpl-status'), {
      keyboard: d.keyboard ? 'connected' : 'not connected',
      ip: d.ip,
      signal: d.rssi + ' dBm',
      uptime: window.kvm.uptime(d.uptime),
      kvm: d.kvm.name,
      version: d.version,
    });
    node.querySelector('[data-f="keyboard"]').className = d.keyboard ? 'ok' : 'err';
    statusEl.replaceChildren(node);

    keyboardPill.classList.toggle('on', d.keyboard);
    keyboardPill.querySelector('[data-f="keyboard"]').textContent = d.keyboard ? 'keyboard connected' : 'keyboard not connected';
    kvmPill.textContent = d.kvm.name;
    actionsEl.dataset.keyboard = d.keyboard ? 'on' : 'off';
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
      const section = fill(tpl('tpl-action-group'), { name });
      list.forEach((a) => {
        const button = fill(tpl('tpl-action'), { label: a.label });
        button.dataset.id = a.id;
        if (a.confirm) button.dataset.confirm = a.confirm;
        const small = button.querySelector('small');
        small.hidden = !a.last;
        if (a.last) small.textContent = 'last ' + (a.last.epoch ? window.kvm.when(a.last.epoch, 'time') : 'up ' + window.kvm.uptime(a.last.uptime));
        section.querySelector('.buttons').append(button);
      });
      sections.push(section);
    });
    actionsEl.replaceChildren(...sections);
  };

  const refreshLog = async () => {
    const r = await api('/log?limit=100');
    if (!r || !r.ok) return;

    const entries = r.data.entries;

    if (!entries.length) {
      const empty = document.createElement('p');
      empty.className = 'muted';
      empty.textContent = 'No activity yet.';
      logEl.replaceChildren(empty);
      return;
    }

    const table = tpl('tpl-log');
    const body = table.querySelector('tbody');
    entries.slice(0, LOG_ROWS).forEach((e) => {
      const row = fill(tpl('tpl-log-row'), {
        time: e.last ? window.kvm.when(e.last) : 'up ' + window.kvm.uptime(e.uptime),
        client: e.client,
        who: e.whoText,
        action: e.action || '-',
        result: e.status + ' ' + e.result + (e.count > 1 ? ' ×' + e.count : ''),
        took: e.ms + ' ms',
      });
      row.className = e.ok ? '' : 'failed';

      body.append(row);
    });
    logEl.replaceChildren(table);
  };

  actionsEl.addEventListener('click', async (e) => {
    const button = e.target.closest('button[data-id]');
    if (!button) return;

    if (button.dataset.confirm && !window.confirm(button.dataset.confirm)) return;

    const buttons = actionsEl.querySelectorAll('button');
    buttons.forEach((b) => { b.disabled = true; });
    const r = await api('/action/' + encodeURIComponent(button.dataset.id), { method: 'POST', timeoutMs: 45000 });
    buttons.forEach((b) => { b.disabled = false; });

    if (!r || r.status === 401) return;
    show(window.kvm.message(r.data, 'The action failed'), r.ok ? 'ok' : 'err');
    refreshActions();
    refreshLog();
  });

  document.addEventListener('kvm:view', (e) => {
    if (e.detail === 'home') refreshActions();
    if (e.detail === 'log') refreshLog();
  });

  refreshStatus();
  setInterval(refreshStatus, STATUS_POLL_MS);
  setInterval(() => {
    if (window.kvm.view === 'log') refreshLog();
  }, LOG_POLL_MS);
})();
