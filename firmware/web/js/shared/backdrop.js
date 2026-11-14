(() => {
  const backdrop = document.getElementById('backdrop');
  if (!backdrop) return;
  const update = () => { backdrop.dataset.paused = String(document.hidden); };
  document.addEventListener('visibilitychange', update);
  document.addEventListener('DOMContentLoaded', () => {
    window.projectReady.finally(() => { backdrop.hidden = false; }).catch(() => {});
  }, { once: true });
  update();
})();
