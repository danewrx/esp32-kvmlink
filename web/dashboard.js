(() => {
  const { api, tpl, fill } = window.kvm;

  const LOG_ROWS = 30;
  const STATUS_POLL_MS = 10000;
  const LOG_POLL_MS = 5000;
  const RESULT_TEXT = {
    404: 'Unknown action',
    403: 'Your account is not allowed to do that',
    503: 'Keyboard not connected',
  };
  const STATUS_TEXT = { 200: 'ok', 401: 'unauthorised', 403: 'forbidden', 404: 'unknown action', 503: 'keyboard not connected' };

  const statusEl = document.getElementById('status');
  const actionsEl = document.getElementById('actions');
  const logEl = document.getElementById('log');
  const resultEl = document.getElementById('result');

  let lastRuns = new Map();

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
      version: d.version,
    });
    node.querySelector('[data-f="keyboard"]').className = d.keyboard ? 'ok' : 'err';
    statusEl.replaceChildren(node);
    actionsEl.dataset.keyboard = d.keyboard ? 'on' : 'off';
  };

  const applyLastRuns = () => {
    actionsEl.querySelectorAll('button[data-id]').forEach((button) => {
      const small = button.querySelector('small');
      const entry = lastRuns.get(button.dataset.id);
      small.hidden = !entry;
      if (entry) small.textContent = 'last ' + (entry.last ? window.kvm.when(entry.last, 'time') : 'up ' + window.kvm.uptime(entry.uptime));
    });
  };

  const refreshActions = async () => {
    if (!window.kvm.signedIn()) return;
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
        button.dataset.label = a.label;
        if (a.confirm) button.dataset.confirm = a.confirm;
        section.querySelector('.buttons').append(button);
      });
      sections.push(section);
    });
    actionsEl.replaceChildren(...sections);
    applyLastRuns();
  };

  const refreshLog = async () => {
    if (!window.kvm.signedIn()) return;
    const r = await api('/log?limit=100');
    if (!r || !r.ok) return;

    const entries = r.data.entries;
    lastRuns = new Map();
    entries.forEach((e) => {
      if (e.status === 200 && !lastRuns.has(e.action)) lastRuns.set(e.action, e);
    });
    applyLastRuns();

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
        who: '',
        action: e.action || '-',
        result: e.status + ' ' + (STATUS_TEXT[e.status] || 'error') + (e.count > 1 ? ' ×' + e.count : ''),
        took: e.ms + ' ms',
      });
      row.className = 's' + e.status;

      const who = row.querySelector('[data-f="who"]');
      if (e.whoType === 'attempt') {
        const tried = document.createElement('span');
        tried.className = 'muted';
        tried.textContent = 'tried:';
        who.append(tried, ' ');
      } else if (e.whoType === 'key') {
        who.append('key: ');
      }
      who.append(e.whoType === 'none' || !e.who ? '-' : e.who);
      body.append(row);
    });
    logEl.replaceChildren(table);
  };

  actionsEl.addEventListener('click', async (e) => {
    const button = e.target.closest('button[data-id]');
    if (!button) return;

    if (actionsEl.dataset.keyboard === 'off') {
      show('The keyboard is not connected to the KVM.', 'err');
      return;
    }
    if (button.dataset.confirm && !window.confirm(button.dataset.confirm)) return;

    const buttons = actionsEl.querySelectorAll('button');
    buttons.forEach((b) => { b.disabled = true; });
    const r = await api('/action/' + encodeURIComponent(button.dataset.id), { method: 'POST' });
    buttons.forEach((b) => { b.disabled = false; });

    if (!r || r.status === 401) return;
    if (r.ok) show('Sent: ' + button.dataset.label, 'ok');
    else show(RESULT_TEXT[r.status] || 'The action failed', 'err');
    refreshLog();
  });

  document.addEventListener('kvm:signin', () => {
    refreshActions();
    refreshLog();
  });

  document.addEventListener('kvm:signout', () => {
    actionsEl.replaceChildren();
    logEl.replaceChildren();
    resultEl.replaceChildren();
    lastRuns = new Map();
  });

  refreshStatus();
  refreshActions();
  refreshLog();
  setInterval(refreshStatus, STATUS_POLL_MS);
  setInterval(refreshLog, LOG_POLL_MS);
})();
