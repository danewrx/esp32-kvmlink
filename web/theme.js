(() => {
  const key = 'kvm-theme';
  const normalize = (value) => ['light', 'dark'].includes(value) ? value : 'auto';
  let theme = 'auto';

  try {
    theme = normalize(localStorage.getItem(key));
  } catch (err) {
    // The theme still works when browser storage is unavailable.
  }

  const apply = (value) => {
    theme = normalize(value);
    document.documentElement.dataset.theme = theme;
    const select = document.getElementById('theme-select');
    if (select) select.value = theme;
  };

  apply(theme);

  document.addEventListener('DOMContentLoaded', () => {
    const select = document.getElementById('theme-select');
    if (!select) return;
    select.value = theme;
    select.addEventListener('change', () => {
      apply(select.value);
      try {
        localStorage.setItem(key, theme);
      } catch (err) {
        // Keep the selection for this page when storage is unavailable.
      }
    });
  });

  window.addEventListener('storage', (event) => {
    if (event.storageArea === localStorage && (event.key === key || event.key === null)) {
      apply(event.newValue);
    }
  });
})();
