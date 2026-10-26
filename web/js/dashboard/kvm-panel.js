(() => {
  if (!window.kvm.signedIn()) return;

  const { api, tpl, fill } = window.kvm;
  const toggle = document.getElementById('kvm-toggle');
  const panel = document.getElementById('kvm-picker-panel');
  const options = document.getElementById('kvm-options');
  const result = document.getElementById('kvm-result');
  const brands = document.getElementById('kvm-brands');
  let selectedBrand;
  let state;
  let busy = false;
  let animation;

  const close = () => {
    if (animation) animation.cancel();
    panel.hidden = true;
    toggle.setAttribute('aria-expanded', 'false');
  };

  const load = async () => {
    const r = await api('/api/kvm');
    if (!r || !r.ok) {
      result.textContent = r ? window.kvm.message(r.data, 'The KVMs could not be loaded.') : 'Cannot reach the board.';
      result.className = 'err';
      return;
    }
    document.getElementById('pill-kvm').textContent = r.data.active.name;
    state = r.data;
    const brandNames = [...new Set(state.profiles.map((profile) => profile.brand))];
    if (!brandNames.includes(selectedBrand)) {
      selectedBrand = state.profiles.find((profile) => profile.id === state.active.id)?.brand || brandNames[0];
    }
    brands.replaceChildren(...brandNames.map((brand) => {
      const button = fill(tpl('tpl-kvm-brand'), { brand });
      button.dataset.brand = brand;
      const logo = state.profiles.find((profile) => profile.brand === brand && profile.brandLogo)?.brandLogo;
      if (logo) {
        const image = button.querySelector('img');
        image.src = logo;
        image.hidden = false;
      }
      return button;
    }));
    render();
  };

  const render = () => {
    brands.querySelectorAll('button').forEach((button) => {
      button.setAttribute('aria-pressed', String(button.dataset.brand === selectedBrand));
      button.disabled = busy;
    });
    options.replaceChildren(...state.profiles.filter((profile) => profile.brand === selectedBrand).map((profile) => {
      const button = fill(tpl('tpl-kvm-option'), { brand: profile.brand, model: profile.model || profile.name });
      button.dataset.profile = profile.id;
      button.setAttribute('aria-pressed', String(profile.id === state.active.id));
      button.disabled = busy;
      const image = button.querySelector('img');
      if (profile.image) image.src = profile.image;
      else image.hidden = true;
      return button;
    }));
  };

  brands.addEventListener('click', (event) => {
    const button = event.target.closest('button[data-brand]');
    if (!button || busy) return;
    selectedBrand = button.dataset.brand;
    render();
  });

  toggle.addEventListener('click', () => {
    if (!panel.hidden) {
      close();
      return;
    }
    result.textContent = '';
    panel.hidden = false;
    toggle.setAttribute('aria-expanded', 'true');
    if (!window.matchMedia('(prefers-reduced-motion: reduce)').matches) {
      animation = panel.animate([
        { opacity: 0, transform: 'translateY(-12px) scaleY(.94)' },
        { opacity: 1, transform: 'translateY(0) scaleY(1)' },
      ], { duration: 200, easing: 'ease-out' });
    }
    load();
  });

  options.addEventListener('click', async (event) => {
    const button = event.target.closest('button[data-profile]');
    if (!button || busy) return;
    if (button.getAttribute('aria-pressed') === 'true') {
      close();
      toggle.focus();
      return;
    }
    busy = true;
    options.querySelectorAll('button').forEach((option) => { option.disabled = true; });
    const r = await api('/api/kvm', {
      method: 'PUT', body: new URLSearchParams({ profile: button.dataset.profile }),
    });
    busy = false;
    options.querySelectorAll('button').forEach((option) => { option.disabled = false; });
    if (r && r.status === 401) return;
    if (!r || !r.ok) {
      result.textContent = r ? window.kvm.message(r.data, 'The KVM could not be changed.') : 'Cannot reach the board.';
      result.className = 'err';
      return;
    }
    location.reload();
  });

  document.addEventListener('click', (event) => {
    if (!event.target.closest('.kvm-picker')) close();
  });
  document.addEventListener('keydown', (event) => {
    if (event.key === 'Escape' && !panel.hidden) {
      close();
      toggle.focus();
    }
  });
  document.addEventListener('focusin', (event) => {
    if (!event.target.closest('.kvm-picker')) close();
  });
  document.addEventListener('kvm:view', close);
})();
