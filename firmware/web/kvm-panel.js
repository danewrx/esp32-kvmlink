(() => {
  if (!window.kvm.signedIn()) return;

  const { api, tpl, fill } = window.kvm;
  const panel = document.getElementById('kvm-panel');
  const form = document.getElementById('kvm-form');
  const select = document.getElementById('kvm-select');
  const submit = form.querySelector('button[type="submit"]');
  const result = document.getElementById('kvm-result');
  const installed = document.getElementById('installed-profiles');
  const catalogue = document.getElementById('catalog-panel');
  const catalogueList = document.getElementById('catalog-list');
  const importForm = document.getElementById('profile-import-form');
  let busy = false;
  let state;

  const say = (text, className) => {
    result.textContent = text;
    result.className = className;
  };

  const lock = (value) => {
    busy = value;
    panel.querySelectorAll('button, input, select').forEach((control) => {
      control.disabled = value || control.dataset.unavailable === 'true';
    });
  };

  const load = async () => {
    const r = await api('/api/kvm');
    if (!r || !r.ok) return;
    state = r.data;
    select.replaceChildren(...state.profiles.map((p) => new Option(p.name, p.id)));
    select.value = state.active.id;
    submit.dataset.unavailable = String(state.profiles.length < 2);
    importForm.querySelector('button').dataset.unavailable = String(!state.storageReady);
    installed.replaceChildren(...state.profiles.map((profile) => {
      const row = fill(tpl('tpl-installed-profile'), { name: profile.name });
      const remove = row.querySelector('button');
      remove.hidden = profile.builtin;
      remove.dataset.profile = profile.id;
      remove.dataset.unavailable = String(!profile.canRemove);
      return row;
    }));
    lock(busy);
    panel.hidden = false;
  };

  const loadCatalogue = async () => {
    const r = await api('/api/kvm/catalog', { timeoutMs: 45000 });
    if (!r || r.status === 401) return;
    if (!r.ok) {
      say(window.kvm.message(r.data, 'The catalogue could not be loaded.'), 'err');
      return;
    }
    catalogueList.replaceChildren(...r.data.profiles.map((profile) => {
      const card = fill(tpl('tpl-catalog-profile'), profile);
      card.querySelector('[data-f="notice"]').hidden = !profile.notice;
      const image = card.querySelector('img');
      if (profile.image) { image.src = profile.image; image.hidden = false; }
      const button = card.querySelector('button');
      button.dataset.profile = profile.id;
      button.dataset.unavailable = String(!profile.canInstall);
      button.disabled = busy || !profile.canInstall;
      return card;
    }));
  };

  const refreshCatalogue = async () => {
    if (busy) return;
    lock(true);
    try { await loadCatalogue(); } finally { lock(false); }
  };
  catalogue.addEventListener('toggle', () => {
    if (catalogue.open && !catalogueList.childElementCount) refreshCatalogue();
  });
  document.getElementById('catalog-refresh').addEventListener('click', refreshCatalogue);

  form.addEventListener('submit', async (e) => {
    e.preventDefault();
    if (busy) return;
    lock(true);
    const r = await api('/api/kvm', { method: 'PUT', body: new URLSearchParams({ profile: select.value }) });
    lock(false);
    if (!r || r.status === 401) return;
    if (!r.ok) { say(window.kvm.message(r.data, 'The KVM could not be changed.'), 'err'); return; }
    location.reload();
  });

  const mutate = async (path, options) => {
    if (busy) return;
    lock(true);
    try {
      const r = await api(path, options);
      if (!r || r.status === 401) return;
      say(window.kvm.message(r.data, ''), r.ok ? 'ok' : 'err');
      if (r.ok) {
        await load();
        if (catalogue.open) await loadCatalogue();
      }
    } finally { lock(false); }
  };

  catalogueList.addEventListener('click', (event) => {
    const button = event.target.closest('button[data-profile]');
    if (button) mutate('/api/kvm/install', { method: 'POST', timeoutMs: 45000, body: new URLSearchParams({ profile: button.dataset.profile }) });
  });
  installed.addEventListener('click', (event) => {
    const button = event.target.closest('button[data-profile]');
    if (button) mutate('/api/kvm/profiles/' + encodeURIComponent(button.dataset.profile), { method: 'DELETE' });
  });
  importForm.addEventListener('submit', async (event) => {
    event.preventDefault();
    if (busy) return;
    const file = document.getElementById('profile-file').files[0];
    let manifest = '';
    if (file) {
      try { manifest = await file.slice(0, state.maxManifestBytes + 1).text(); }
      catch (err) { say('The selected file could not be read.', 'err'); return; }
    }
    await mutate('/api/kvm/import', { method: 'POST', body: new URLSearchParams({ manifest }) });
  });

  load();
})();
