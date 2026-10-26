(() => {
  if (!window.kvm.signedIn()) return;

  const { api, tpl, fill } = window.kvm;
  const toggle = document.getElementById('kvm-toggle');
  const panel = document.getElementById('kvm-picker-panel');
  const options = document.getElementById('kvm-options');
  const result = document.getElementById('kvm-result');
  const brands = document.getElementById('kvm-brands');
  const installed = document.getElementById('installed-profiles');
  const catalogue = document.getElementById('catalog-panel');
  const catalogueList = document.getElementById('catalog-list');
  const importForm = document.getElementById('profile-import-form');
  let catalogueProfiles = [];
  let selectedBrand;
  let state;
  let busy = false;
  let animation;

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

  const close = () => {
    if (animation) animation.cancel();
    panel.hidden = true;
    toggle.setAttribute('aria-expanded', 'false');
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
    const brandNames = [...new Set(profiles.map((profile) => profile.brand))];
    if (!brandNames.includes(selectedBrand)) {
      selectedBrand = profiles.find((profile) => profile.id === state.active.id)?.brand || brandNames[0];
    }
    brands.replaceChildren(...brandNames.map((brand) => {
      const button = fill(tpl('tpl-kvm-brand'), { brand });
      button.dataset.brand = brand;
      button.setAttribute('aria-pressed', String(brand === selectedBrand));
      const logo = profiles.find((profile) => profile.brand === brand && profile.brandLogo)?.brandLogo;
      if (logo) {
        const image = button.querySelector('img');
        image.src = logo;
        image.hidden = false;
      }
      return button;
    }));
    options.replaceChildren(...profiles.filter((profile) => profile.brand === selectedBrand).map((profile) => {
      const button = fill(tpl('tpl-kvm-option'), { brand: profile.brand, model: profile.model || profile.name });
      button.dataset.profile = profile.id;
      button.setAttribute('aria-pressed', String(profile.id === state.active.id));
      const image = button.querySelector('img');
      if (profile.image) image.src = profile.image;
      else image.hidden = true;
      return button;
    }));
    lock(busy);
  };

  const load = async () => {
    const r = await api('/api/kvm');
    if (!r || !r.ok) {
      say(r ? window.kvm.message(r.data, 'The KVMs could not be loaded.') : 'Cannot reach the board.', 'err');
      return;
    }
    state = r.data;
    document.getElementById('pill-kvm').textContent = state.active.name;
    importForm.querySelector('button').dataset.unavailable = String(!state.storageReady);
    installed.replaceChildren(...state.profiles.map((profile) => {
      const row = fill(tpl('tpl-installed-profile'), { name: profile.name });
      const remove = row.querySelector('button');
      remove.hidden = profile.builtin;
      remove.dataset.profile = profile.id;
      remove.dataset.unavailable = String(!profile.canRemove);
      return row;
    }));
    render();
  };

  const loadCatalogue = async () => {
    const r = await api('/api/kvm/catalog', { timeoutMs: 45000 });
    if (!r || r.status === 401) return;
    if (!r.ok) {
      say(window.kvm.message(r.data, 'The catalogue could not be loaded.'), 'err');
      return;
    }
    catalogueProfiles = r.data.profiles;
    catalogueList.replaceChildren(...catalogueProfiles.map((profile) => {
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
    render();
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

  brands.addEventListener('click', (event) => {
    const button = event.target.closest('button[data-brand]');
    if (!button || busy) return;
    selectedBrand = button.dataset.brand;
    render();
  });

  toggle.addEventListener('click', async () => {
    if (!panel.hidden) { close(); return; }
    result.textContent = '';
    panel.hidden = false;
    toggle.setAttribute('aria-expanded', 'true');
    if (!window.matchMedia('(prefers-reduced-motion: reduce)').matches) {
      animation = panel.animate([
        { opacity: 0, transform: 'translateY(-12px) scaleY(.94)' },
        { opacity: 1, transform: 'translateY(0) scaleY(1)' },
      ], { duration: 200, easing: 'ease-out' });
    }
    if (busy) return;
    lock(true);
    try { await load(); } finally { lock(false); }
  });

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
      say(r ? window.kvm.message(r.data, 'The KVM could not be changed.') : 'Cannot reach the board.', 'err');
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
    if (!event.target.closest('.kvm-picker')) close();
  });
  document.addEventListener('keydown', (event) => {
    if (event.key === 'Escape' && !panel.hidden) { close(); toggle.focus(); }
  });
  document.addEventListener('focusin', (event) => {
    if (!event.target.closest('.kvm-picker')) close();
  });
  document.addEventListener('kvm:view', close);
})();
