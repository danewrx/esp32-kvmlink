(() => {
  if (!window.kvm.signedIn()) return;

  const { api, tpl, fill } = window.kvm;
  const toggle = document.getElementById('kvm-toggle');
  const panel = document.getElementById('kvm-picker-panel');
  const options = document.getElementById('kvm-options');
  const result = document.getElementById('kvm-result');
  const catalogue = document.getElementById('view-store');
  const storeResult = document.getElementById('catalog-result');
  const catalogueList = document.getElementById('catalog-list');
  const importForm = document.getElementById('profile-import-form');
  let animation;
  let storeRefreshPending = false;
  let catalogueProfiles = [];
  let state;
  let busy = false;

  const say = (text, className, target = storeResult) => {
    target.textContent = text;
    target.className = className;
  };

  const lock = (value) => {
    busy = value;
    toggle.disabled = value && panel.hidden;
    [panel, catalogue].forEach((container) => {
      container.querySelectorAll('button, input, select').forEach((control) => {
        control.disabled = value || control.dataset.unavailable === 'true';
      });
    });
    if (!value && storeRefreshPending) {
      storeRefreshPending = false;
      if (window.kvm.view === 'store') queueMicrotask(() => refreshStore());
    }
  };

  const close = () => {
    if (animation) animation.cancel();
    panel.hidden = true;
    toggle.setAttribute('aria-expanded', 'false');
  };

  const open = () => {
    panel.hidden = false;
    toggle.setAttribute('aria-expanded', 'true');
    if (!window.matchMedia('(prefers-reduced-motion: reduce)').matches) {
      animation = panel.animate([
        { opacity: 0, transform: 'translateY(-12px) scaleY(.94)' },
        { opacity: 1, transform: 'translateY(0) scaleY(1)' },
      ], { duration: 200, easing: 'ease-out' });
    }
  };

  const fillImages = (card, profile) => {
    const image = card.querySelector('.catalog-photo');
    if (profile.image) { image.src = profile.image; image.hidden = false; }
    if (profile.brandLogo) {
      const logo = card.querySelector('.catalog-brand-logo');
      logo.src = profile.brandLogo;
      logo.hidden = false;
      card.querySelector('.catalog-logo svg').setAttribute('hidden', '');
    }
  };

  const render = () => {
    if (!state) return;
    const profiles = state.profiles.map((profile) => {
      const metadata = catalogueProfiles.find((entry) => entry.id === profile.id);
      return {
        ...profile,
        image: profile.image || metadata?.image,
        brandLogo: profile.brandLogo || metadata?.brandLogo,
      };
    });
    options.replaceChildren(...profiles.map((profile) => {
      const button = fill(tpl('tpl-kvm-option'), { ...profile, model: profile.model || profile.name });
      button.dataset.profile = profile.id;
      button.setAttribute('aria-pressed', String(profile.id === state.active.id));
      fillImages(button, profile);
      return button;
    }));
    lock(busy);
  };

  const renderStore = () => {
    if (!state) return;
    const profiles = [...catalogueProfiles];
    state.profiles.forEach((profile) => {
      if (!profiles.some((entry) => entry.id === profile.id)) {
        profiles.push({ ...profile, profileVersion: profile.version });
      }
    });
    catalogueList.replaceChildren(...profiles.map((profile) => {
      const local = state.profiles.find((entry) => entry.id === profile.id);
      const card = fill(tpl('tpl-catalog-profile'), profile);
      card.querySelector('[data-f="description"]').hidden = !profile.description;
      card.querySelector('[data-f="notice"]').hidden = !profile.notice;
      fillImages(card, { ...profile, brandLogo: profile.brandLogo || local?.brandLogo });
      const install = card.querySelector('[data-action="install"]');
      install.dataset.profile = profile.id;
      install.hidden = !profile.installLabel || Boolean(local && !profile.canInstall);
      install.dataset.unavailable = String(!profile.canInstall);
      card.querySelector('.catalog-status').hidden = !local || !profile.installLabel || profile.canInstall;
      const uninstall = card.querySelector('[data-action="uninstall"]');
      uninstall.dataset.profile = profile.id;
      uninstall.hidden = !local || local.builtin;
      uninstall.dataset.unavailable = String(!local?.canRemove);
      card.querySelector('.catalog-actions').hidden = install.hidden && uninstall.hidden;
      return card;
    }));
    lock(busy);
  };

  const load = async (target = result) => {
    const r = await api('/api/kvm');
    if (!r || !r.ok) {
      say(r ? window.kvm.message(r.data, 'The KVMs could not be loaded.') : 'Cannot reach the board.', 'err', target);
      return false;
    }
    state = r.data;
    document.getElementById('pill-kvm').textContent = state.active.name;
    importForm.querySelector('button').dataset.unavailable = String(!state.storageReady);
    render();
    renderStore();
    return true;
  };

  const loadCatalogue = async () => {
    const r = await api('/api/kvm/catalog', { timeoutMs: 45000 });
    if (!r || r.status === 401) return;
    if (!r.ok) {
      say(window.kvm.message(r.data, 'The catalogue could not be loaded.'), 'err');
      return;
    }
    catalogueProfiles = r.data.profiles;
    renderStore();
    render();
  };

  toggle.addEventListener('click', async () => {
    if (!panel.hidden) { close(); return; }
    open();
    if (busy) return;
    result.textContent = '';
    lock(true);
    try { await load(); }
    finally { lock(false); }
  });

  const refreshStore = async () => {
    if (busy) { storeRefreshPending = true; return; }
    storeResult.textContent = '';
    lock(true);
    try {
      if (await load(storeResult)) await loadCatalogue();
    } finally { lock(false); }
  };
  document.getElementById('catalog-refresh').addEventListener('click', refreshStore);

  options.addEventListener('click', async (event) => {
    const button = event.target.closest('button[data-profile]');
    if (!button || busy) return;
    if (button.getAttribute('aria-pressed') === 'true') {
      close();
      toggle.focus();
      return;
    }
    lock(true);
    const r = await api('/api/kvm', {
      method: 'PUT', body: new URLSearchParams({ profile: button.dataset.profile }),
    });
    lock(false);
    if (r && r.status === 401) return;
    if (!r || !r.ok) {
      say(r ? window.kvm.message(r.data, 'The KVM could not be changed.') : 'Cannot reach the board.', 'err', result);
      return;
    }
    location.reload();
  });

  const mutate = async (path, request) => {
    if (busy) return;
    lock(true);
    try {
      const r = await api(path, request);
      if (!r || r.status === 401) return;
      say(window.kvm.message(r.data, ''), r.ok ? 'ok' : 'err');
      if (r.ok && await load(storeResult)) {
        if (!catalogue.hidden) await loadCatalogue();
      }
    } finally { lock(false); }
  };
  catalogueList.addEventListener('click', (event) => {
    const button = event.target.closest('button[data-profile]');
    if (!button) return;
    if (button.dataset.action === 'uninstall') {
      mutate('/api/kvm/profiles/' + encodeURIComponent(button.dataset.profile), { method: 'DELETE' });
    } else {
      mutate('/api/kvm/install', { method: 'POST', timeoutMs: 45000, body: new URLSearchParams({ profile: button.dataset.profile }) });
    }
  });
  importForm.addEventListener('submit', async (event) => {
    event.preventDefault();
    if (busy || !state) return;
    const file = document.getElementById('profile-file').files[0];
    let manifest = '';
    if (file) {
      try { manifest = await file.slice(0, state.maxManifestBytes + 1).text(); }
      catch (err) { say('The selected file could not be read.', 'err'); return; }
    }
    await mutate('/api/kvm/import', { method: 'POST', body: new URLSearchParams({ manifest }) });
  });

  document.addEventListener('click', (event) => {
    if (!toggle.contains(event.target) && !panel.contains(event.target)) close();
  });
  document.addEventListener('keydown', (event) => {
    if (event.key !== 'Escape') return;
    if (!panel.hidden) { close(); toggle.focus(); }
  });
  document.addEventListener('focusin', (event) => {
    if (!toggle.contains(event.target) && !panel.contains(event.target)) close();
  });
  document.addEventListener('kvm:view', (event) => {
    close();
    if (event.detail === 'store') refreshStore();
  });
})();
