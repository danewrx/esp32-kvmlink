(() => {
  const canvas = document.getElementById('backdrop');
  const reduceMotion = window.matchMedia('(prefers-reduced-motion: reduce)');
  if (!canvas || reduceMotion.matches) return;

  const ctx = canvas.getContext('2d');
  if (!ctx) return;
  const GLYPHS = [...'▄▀█░▒▓▐▌▖▗▘▝▙▛▜▟'];
  const CELL = 16;
  const FRAME_MS = 55;
  const WARM_UP_STEPS = 12;

  let columns = [];
  let width = 0;
  let height = 0;
  let rows = 0;
  let color = '';
  let frame = 0;
  let last = 0;

  const spawn = (anywhere) => ({
    row: anywhere ? Math.random() * rows : -Math.random() * rows * 0.6,
    every: 1 + Math.floor(Math.random() * 3),
    tick: 0,
  });

  const step = () => {
    ctx.globalCompositeOperation = 'destination-out';
    ctx.fillStyle = 'rgba(0, 0, 0, 0.1)';
    ctx.fillRect(0, 0, width, height);
    ctx.globalCompositeOperation = 'source-over';
    ctx.fillStyle = color;

    columns.forEach((column, i) => {
      column.tick += 1;
      if (column.tick % column.every) return;
      column.row += 1;
      if (column.row > rows && Math.random() > 0.97) Object.assign(column, spawn(false));
      if (column.row < 0 || column.row > rows) return;
      ctx.fillText(GLYPHS[Math.floor(Math.random() * GLYPHS.length)], i * CELL, Math.floor(column.row) * CELL);
    });
  };

  const resize = () => {
    const ratio = Math.min(window.devicePixelRatio || 1, 2);
    width = window.innerWidth;
    height = window.innerHeight;
    canvas.width = width * ratio;
    canvas.height = height * ratio;
    ctx.setTransform(ratio, 0, 0, ratio, 0, 0);
    ctx.font = CELL + 'px ui-monospace, "DejaVu Sans Mono", "Cascadia Mono", Consolas, monospace';
    ctx.textBaseline = 'top';
    color = getComputedStyle(canvas).color;
    rows = Math.ceil(height / CELL);
    columns = Array.from({ length: Math.ceil(width / CELL) }, () => spawn(true));
    for (let i = 0; i < WARM_UP_STEPS; i++) step();
  };

  const loop = (now) => {
    frame = requestAnimationFrame(loop);
    if (now - last < FRAME_MS) return;
    last = now;
    step();
  };

  const start = () => {
    cancelAnimationFrame(frame);
    if (!document.hidden && !reduceMotion.matches) frame = requestAnimationFrame(loop);
  };

  let resizing = 0;
  window.addEventListener('resize', () => {
    clearTimeout(resizing);
    resizing = setTimeout(resize, 150);
  });
  document.addEventListener('visibilitychange', start);
  reduceMotion.addEventListener('change', () => {
    cancelAnimationFrame(frame);
    if (reduceMotion.matches) ctx.clearRect(0, 0, width, height);
    else start();
  });

  resize();
  start();
})();
