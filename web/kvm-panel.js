(() => {
  if (!window.kvm.signedIn()) return;

  const { api } = window.kvm;

  const panel = document.getElementById('kvm-panel');
  const form = document.getElementById('kvm-form');
  const select = document.getElementById('kvm-select');
  const submit = form.querySelector('button[type="submit"]');
  const result = document.getElementById('kvm-result');

  const say = (text, className) => {
    result.textContent = text;
    result.className = className;
  };

  const load = async () => {
    const r = await api('/api/kvm');
    if (!r || !r.ok) return;
    select.replaceChildren(...r.data.profiles.map((p) => new Option(p.name, p.id)));
    select.value = r.data.active.id;
    // with one KVM there is nothing to change to
    submit.disabled = r.data.profiles.length < 2;
    panel.hidden = false;
  };

  form.addEventListener('submit', async (e) => {
    e.preventDefault();
    const r = await api('/api/kvm', { method: 'PUT', body: new URLSearchParams({ profile: select.value }) });
    if (!r || r.status === 401) return;
    if (!r.ok) {
      say(window.kvm.message(r.data, 'The KVM could not be changed.'), 'err');
      return;
    }
    location.reload();
  });

  load();
})();
