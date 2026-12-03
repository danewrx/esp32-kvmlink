(() => {
  const preferences = [
    { name: 'theme', key: 'kvm-theme', values: ['auto', 'light', 'dark'], fallback: 'auto' },
    { name: 'accent', key: 'kvm-accent', values: ['red', 'blue', 'purple', 'pink', 'orange', 'green', 'teal', 'custom'], fallback: 'red' },
  ];

  const customKey = 'kvm-custom-accent';
  const applyCustom = (value) => {
    const colour = /^#[0-9a-f]{6}$/i.test(value) ? value : '#f0a0a5';
    document.documentElement.style.setProperty('--custom-accent', colour);
    const picker = document.getElementById('custom-accent');
    if (picker) picker.value = colour;
    return colour;
  };
  let customColour;
  try {
    customColour = localStorage.getItem(customKey);
  } catch (err) {
    // Use the default colour when storage is unavailable.
  }
  customColour = applyCustom(customColour);

  const apply = (preference, value) => {
    preference.value = preference.values.includes(value) ? value : preference.fallback;
    document.documentElement.dataset[preference.name] = preference.value;
    document.querySelectorAll('input[name="' + preference.name + '"]').forEach((input) => {
      input.checked = input.value === preference.value;
    });
  };

  preferences.forEach((preference) => {
    let value = preference.fallback;
    try {
      value = localStorage.getItem(preference.key);
    } catch (err) {
      // Appearance still works when browser storage is unavailable.
    }
    apply(preference, value);
  });

  document.addEventListener('DOMContentLoaded', () => {
    applyCustom(customColour);
    const picker = document.getElementById('custom-accent');
    if (picker) picker.addEventListener('input', () => {
      customColour = applyCustom(picker.value);
      const accent = preferences.find((preference) => preference.name === 'accent');
      apply(accent, 'custom');
      try {
        localStorage.setItem(customKey, customColour);
        localStorage.setItem(accent.key, 'custom');
      } catch (err) {
        // Keep the colour for this page when storage is unavailable.
      }
    });
    preferences.forEach((preference) => {
      apply(preference, preference.value);
      document.querySelectorAll('input[name="' + preference.name + '"]').forEach((input) => {
        input.addEventListener('change', () => {
          if (!input.checked) return;
          apply(preference, input.value);
          try {
            localStorage.setItem(preference.key, preference.value);
          } catch (err) {
            // Keep the selection for this page when storage is unavailable.
          }
        });
      });
    });
  });

  window.addEventListener('storage', (event) => {
    if (event.key === customKey || event.key === null) customColour = applyCustom(event.newValue);
    preferences.forEach((preference) => {
      if (event.key === preference.key || event.key === null) apply(preference, event.newValue);
    });
  });
})();
