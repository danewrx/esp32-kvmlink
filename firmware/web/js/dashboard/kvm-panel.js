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
  const searchInput = document.getElementById('catalog-search');
  const brandFilter = document.getElementById('catalog-brand-filter');
  const statusFilter = document.getElementById('catalog-status-filter');
  const clearFilters = document.getElementById('catalog-clear-filters');
  const importForm = document.getElementById('profile-import-form');
  const importResult = document.getElementById('import-result');
  const management = document.getElementById('profile-management');
  const packages = document.getElementById('installed-packages');
  const packagesResult = document.getElementById('packages-result');
  const updatesResult = document.getElementById('packages-updates-result');
  const sourceForm = document.getElementById('catalog-source-form');
  const sourceInput = document.getElementById('catalog-source-url');
  const sourceResult = document.getElementById('catalog-source-result');
  let animation;
  let viewRefreshPending = false;
  let catalogueProfiles = [];
  let catalogueLoaded = false;
  let state;
  let busy = false;

  const say = (text, className, target = storeResult) => {
    target.textContent = text;
    target.className = className;
  };

  const lock = (value) => {
    busy = value;
    toggle.disabled = value && panel.hidden;
    [panel, catalogue, management, importForm, sourceForm].forEach((container) => {
      container.querySelectorAll('button, input, select').forEach((control) => {
        control.disabled = value || control.dataset.unavailable === 'true';
      });
    });
    if (!value && viewRefreshPending) {
      viewRefreshPending = false;
      if (['store', 'settings'].includes(window.kvm.view)) queueMicrotask(() => refreshProfiles());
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

  const applyStoreFilters = () => {
    const terms = searchInput.value.trim().toLocaleLowerCase().split(/\s+/).filter(Boolean);
    const brand = brandFilter.value;
    const status = statusFilter.value;
    const matches = catalogueProfiles.filter((profile) => {
      if (brand && profile.brand !== brand) return false;
      if (status === 'installed' && !profile.installed) return false;
      if (status === 'uninstalled' && profile.installed) return false;
      if (status === 'updates' && !profile.updateAvailable) return false;
      if (status === 'builtin' && !profile.builtin) return false;
      const text = [profile.id, profile.name, profile.model, profile.brand, profile.description, '@' + (profile.author || '')].join(' ').toLocaleLowerCase();
      return terms.every((term) => text.includes(term));
    });
    const visibleIds = new Set(matches.map((profile) => profile.id));
    [...catalogueList.children].forEach((card) => { card.hidden = !visibleIds.has(card.dataset.profile); });
    document.getElementById('catalog-visible-count').textContent = matches.length;
    document.getElementById('catalog-total-count').textContent = catalogueProfiles.length;
    document.getElementById('catalog-filter-summary').hidden = !catalogueLoaded;
    document.getElementById('catalog-empty').hidden = !catalogueLoaded || matches.length > 0;
    clearFilters.hidden = !terms.length && !brand && !status;
  };

  const renderStore = () => {
    if (!state) return;
    const selectedBrand = brandFilter.value;
    const brands = [...new Set(catalogueProfiles.map((profile) => profile.brand).filter(Boolean))].sort((a, b) => a.localeCompare(b));
    brandFilter.replaceChildren(brandFilter.options[0], ...brands.map((brand) => new Option(brand, brand)));
    brandFilter.value = brands.includes(selectedBrand) ? selectedBrand : '';
    catalogueList.replaceChildren(...catalogueProfiles.map((profile) => {
      const local = state.profiles.find((entry) => entry.id === profile.id);
      const card = fill(tpl('tpl-catalog-profile'), profile);
      card.dataset.profile = profile.id;
      card.querySelector('[data-f="description"]').hidden = !profile.description;
      card.querySelector('[data-f="notice"]').hidden = !profile.notice;
      card.querySelector('[data-f="updateSummary"]').hidden = !profile.updateAvailable;
      fillImages(card, { ...profile, brandLogo: profile.brandLogo || local?.brandLogo });
      const install = card.querySelector('[data-action="install"]');
      install.dataset.profile = profile.id;
      install.hidden = !profile.installLabel || Boolean(local && !profile.canInstall && !profile.updateAvailable);
      install.dataset.unavailable = String(!profile.canInstall);
      card.querySelector('.catalog-status').hidden = !local || !profile.installLabel || profile.canInstall || profile.updateAvailable;
      const uninstall = card.querySelector('[data-action="uninstall"]');
      uninstall.dataset.profile = profile.id;
      uninstall.hidden = !local || local.builtin;
      uninstall.dataset.unavailable = String(!local?.canRemove);
      card.querySelector('.catalog-actions').hidden = install.hidden && uninstall.hidden;
      return card;
    }));
    applyStoreFilters();
    lock(busy);
  };

  document.getElementById('catalog-filters').addEventListener('submit', (event) => event.preventDefault());
  searchInput.addEventListener('input', applyStoreFilters);
  brandFilter.addEventListener('change', applyStoreFilters);
  statusFilter.addEventListener('change', applyStoreFilters);
  clearFilters.addEventListener('click', () => {
    searchInput.value = '';
    brandFilter.value = '';
    statusFilter.value = '';
    applyStoreFilters();
    searchInput.focus();
  });

  const renderPackages = () => {
    if (!state) return;
    packages.replaceChildren(...state.profiles.map((profile) => {
      const metadata = catalogueProfiles.find((entry) => entry.id === profile.id);
      const updateAvailable = Boolean(metadata?.updateAvailable);
      const row = fill(tpl('tpl-installed-package'), {
        ...profile,
        model: profile.model || profile.name,
        installLabel: metadata?.installLabel || '',
        updateSummary: metadata?.updateSummary || '',
        updateNotice: updateAvailable ? metadata.notice : '',
      });
      row.querySelector('[data-builtin]').hidden = !profile.builtin;
      row.querySelector('[data-active]').hidden = profile.id !== state.active.id;
      row.querySelector('small').hidden = !profile.version;
      row.querySelector('[data-f="updateSummary"]').hidden = !updateAvailable;
      row.querySelector('[data-f="updateNotice"]').hidden = !updateAvailable || !metadata.notice;
      const update = row.querySelector('[data-action="update"]');
      update.dataset.profile = profile.id;
      update.hidden = !updateAvailable;
      update.dataset.unavailable = String(!metadata?.canUpdate);
      const uninstall = row.querySelector('[data-action="uninstall"]');
      uninstall.dataset.profile = profile.id;
      uninstall.dataset.unavailable = String(!profile.canRemove);
      return row;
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
    ['catalog-profile-usage', 'packages-profile-usage'].forEach((id) => {
      const overview = fill(tpl('tpl-profile-usage'), state.profileSlots);
      const progress = overview.querySelector('progress');
      progress.max = state.profileSlots.max;
      progress.value = state.profileSlots.used;
      progress.setAttribute('aria-valuetext', state.profileSlots.message);
      const container = document.getElementById(id);
      container.replaceChildren(overview);
      container.hidden = false;
    });
    importForm.querySelector('button').dataset.unavailable = String(!state.storageReady);
    render();
    renderStore();
    renderPackages();
    return true;
  };

  const loadCatalogue = async (target = storeResult) => {
    const r = await api('/api/kvm/catalog', { timeoutMs: 45000 });
    if (r?.status === 401) return;
    if (!r || !r.ok) {
      catalogueProfiles = [];
      catalogueLoaded = false;
      renderStore();
      renderPackages();
      say(r ? window.kvm.message(r.data, 'The catalogue could not be loaded.') : 'Cannot reach the board.', 'err', target);
      return;
    }
    catalogueProfiles = r.data.profiles;
    catalogueLoaded = true;
    renderStore();
    renderPackages();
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

  const renderSource = (data) => {
    sourceInput.value = data.url;
    document.getElementById('catalog-source-help').textContent = data.help;
    document.getElementById('catalog-source-warning').textContent = data.warning || '';
    document.getElementById('catalog-source-callout').hidden = !data.warning;
    sourceForm.querySelectorAll('input, button').forEach((control) => {
      delete control.dataset.unavailable;
    });
    lock(busy);
  };

  const loadSource = async () => {
    const r = await api('/api/kvm/catalog/source');
    if (!r) { say('Cannot reach the board.', 'err', sourceResult); return; }
    if (r.status === 401) return;
    if (!r.ok) { say(window.kvm.message(r.data, ''), 'err', sourceResult); return; }
    renderSource(r.data);
  };

  const refreshProfiles = async () => {
    if (busy) { viewRefreshPending = true; return; }
    const store = window.kvm.view === 'store';
    const target = store ? storeResult : packagesResult;
    target.textContent = '';
    updatesResult.textContent = '';
    lock(true);
    try {
      const loaded = await load(target);
      if (!store) await loadSource();
      if (loaded) await loadCatalogue(store ? storeResult : updatesResult);
    } finally { lock(false); }
  };
  document.getElementById('catalog-refresh').addEventListener('click', refreshProfiles);
  document.getElementById('packages-refresh').addEventListener('click', refreshProfiles);

  const saveSource = async (reset) => {
    if (busy) return;
    const request = reset ? { method: 'DELETE' } : {
      method: 'PUT', body: new URLSearchParams({ url: sourceInput.value }),
    };
    sourceResult.textContent = '';
    lock(true);
    try {
      const r = await api('/api/kvm/catalog/source', request);
      if (!r) { say('Cannot reach the board.', 'err', sourceResult); return; }
      if (r.status === 401) return;
      say(window.kvm.message(r.data, ''), r.ok ? 'ok' : 'err', sourceResult);
      if (r.ok) {
        renderSource(r.data);
        catalogueProfiles = [];
        catalogueLoaded = false;
        storeResult.textContent = '';
        updatesResult.textContent = '';
        renderStore();
        renderPackages();
        render();
      }
    } finally { lock(false); }
  };
  sourceForm.addEventListener('submit', (event) => {
    event.preventDefault();
    saveSource(false);
  });
  document.getElementById('catalog-source-reset').addEventListener('click', () => saveSource(true));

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

  const mutate = async (path, request, target = storeResult) => {
    if (busy) return;
    lock(true);
    try {
      const r = await api(path, request);
      if (!r) { say('Cannot reach the board.', 'err', target); return; }
      if (r.status === 401) return;
      say(window.kvm.message(r.data, ''), r.ok ? 'ok' : 'err', target);
      if (r.ok && await load(target)) {
        if (!catalogue.hidden || window.kvm.view === 'settings') {
          const checkResult = window.kvm.view === 'settings' ? updatesResult : storeResult;
          checkResult.textContent = '';
          await loadCatalogue(checkResult);
        }
      }
    } finally { lock(false); }
  };
  const uninstall = (profileId, target = storeResult) => {
    const profile = state?.profiles.find((entry) => entry.id === profileId);
    if (busy || !profile?.canRemove || !window.confirm(profile.removeConfirm)) return;
    mutate('/api/kvm/profiles/' + encodeURIComponent(profileId), { method: 'DELETE' }, target);
  };
  catalogueList.addEventListener('click', (event) => {
    const button = event.target.closest('button[data-profile]');
    if (!button) return;
    if (button.dataset.action === 'uninstall') {
      uninstall(button.dataset.profile);
    } else {
      mutate('/api/kvm/install', { method: 'POST', timeoutMs: 45000, body: new URLSearchParams({ profile: button.dataset.profile }) });
    }
  });
  packages.addEventListener('click', (event) => {
    const button = event.target.closest('button[data-profile]');
    if (!button) return;
    if (button.dataset.action === 'update') {
      mutate('/api/kvm/install', { method: 'POST', timeoutMs: 45000, body: new URLSearchParams({ profile: button.dataset.profile }) }, packagesResult);
    } else {
      uninstall(button.dataset.profile, packagesResult);
    }
  });
  importForm.addEventListener('submit', async (event) => {
    event.preventDefault();
    if (busy || !state) return;
    const file = document.getElementById('profile-file').files[0];
    let manifest = '';
    if (file) {
      try { manifest = await file.slice(0, state.maxManifestBytes + 1).text(); }
      catch (err) { say('The selected file could not be read.', 'err', importResult); return; }
    }
    await mutate('/api/kvm/import', { method: 'POST', body: new URLSearchParams({ manifest }) }, importResult);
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
    if (['store', 'settings'].includes(event.detail)) refreshProfiles();
  });
})();
