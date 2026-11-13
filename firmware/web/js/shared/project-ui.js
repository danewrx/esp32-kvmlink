(() => {
  const valueAt = (key) => key.split('.').reduce((value, part) => value?.[part], window.project);
  document.addEventListener('DOMContentLoaded', async () => {
    let project;
    try {
      project = await window.projectReady;
    } catch (error) {
      document.body.classList.remove('pending');
      window.kvm?.finishStartup(true);
      const message = document.getElementById('banner') || document.createElement('p');
      message.className = 'err';
      message.setAttribute('role', 'alert');
      message.textContent = 'Project settings could not be loaded. Please reload the page.';
      message.hidden = false;
      if (!message.isConnected) document.querySelector('main').prepend(message);
      return;
    }
    for (const [binding, attribute] of [['text', 'textContent'], ['href', 'href'], ['src', 'src'], ['label', 'aria-label']]) {
      document.querySelectorAll('[data-project-' + binding + ']').forEach((element) => {
        const value = valueAt(element.getAttribute('data-project-' + binding));
        if (typeof value !== 'string') return;
        if (binding === 'text') element.textContent = value;
        else element.setAttribute(attribute, value);
      });
    }
    const svg = document.querySelector('.project-qr');
    if (!svg) return;
    const code = qrcode(0, 'M');
    code.addData(project.urls.repository);
    code.make();
    const size = code.getModuleCount();
    svg.setAttribute('viewBox', '0 0 ' + (size + 8) + ' ' + (size + 8));
    svg.setAttribute('shape-rendering', 'crispEdges');
    const draw = (fill, d) => {
      const path = document.createElementNS('http://www.w3.org/2000/svg', 'path');
      path.setAttribute('fill', fill);
      path.setAttribute('d', d);
      svg.append(path);
    };
    draw('#fff', 'M0 0h' + (size + 8) + 'v' + (size + 8) + 'H0z');
    let modules = '';
    for (let row = 0; row < size; row++) {
      for (let col = 0; col < size; col++) {
        if (code.isDark(row, col)) modules += 'M' + (col + 4) + ' ' + (row + 4) + 'h1v1h-1z';
      }
    }
    draw('#000', modules);
  });
})();
