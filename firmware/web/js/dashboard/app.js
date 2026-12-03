(async () => {
  const kvm = window.kvm;
  const domReady = new Promise((resolve) => document.addEventListener('DOMContentLoaded', resolve, { once: true }));
  let project;
  try { [project] = await Promise.all([window.projectReady, domReady]); } catch (error) { return; }

  // Back after signing out can restore this page from the cache
  const guard = () => {
    if (kvm.signedIn()) return true;
    kvm.toLogin();
    return false;
  };
  window.addEventListener('pageshow', (e) => {
    if (e.persisted) guard();
  });
  if (!guard()) return;

  const session = await kvm.api('/api/session');
  if (!session?.ok) {
    if (session?.status !== 401) {
      const startup = document.getElementById('startup-loading');
      const message = document.createElement('p');
      message.textContent = 'The session could not be checked.';
      const retry = document.createElement('button');
      retry.textContent = 'Retry';
      retry.addEventListener('click', () => location.reload());
      startup.replaceChildren(message, retry);
    }
    return;
  }
  kvm.admin = session.data.admin === true;
  kvm.multipleAccounts = session.data.multipleAccounts === true;
  document.querySelectorAll('[data-admin-only]').forEach((element) => { element.hidden = !kvm.admin; });
  document.getElementById('kvm-toggle').disabled = !kvm.admin;

  const passwordForm = document.getElementById('password-form');
  const passwordMessage = document.getElementById('password-message');
  const passwordDialog = document.getElementById('password-dialog');
  const passwordSuccess = document.getElementById('password-success');

  document.getElementById('change-password').addEventListener('click', () => {
    passwordMessage.textContent = '';
    passwordSuccess.textContent = '';
    passwordDialog.showModal();
    document.getElementById('current-password').focus();
  });
  document.getElementById('close-password-dialog').addEventListener('click', () => passwordDialog.close());
  passwordDialog.addEventListener('close', () => {
    passwordForm.reset();
    passwordForm.querySelectorAll('[data-password]').forEach((button) => {
      document.getElementById(button.dataset.password).type = 'password';
      button.setAttribute('aria-pressed', 'false');
      button.setAttribute('aria-label', 'Show password');
    });
  });
  passwordForm.addEventListener('click', (event) => {
    const button = event.target.closest('[data-password]');
    if (!button) return;
    const input = document.getElementById(button.dataset.password);
    const visible = input.type === 'password';
    input.type = visible ? 'text' : 'password';
    button.setAttribute('aria-pressed', String(visible));
    button.setAttribute('aria-label', visible ? 'Hide password' : 'Show password');
  });
  document.addEventListener('kvm:view', (event) => {
    if (event.detail !== 'account' && passwordDialog.open) passwordDialog.close();
  });

  document.getElementById('whoami-name').textContent = session.data.user;
  document.getElementById('whoami-role').textContent = kvm.admin ? '(Administrator)' : '(Operator)';

  // Scripts for a view listen for kvm:view.
  const VIEWS = ['home', 'log', 'store', 'settings', 'users', 'account', 'about'];
  const canView = (view) => {
    if (view === 'users') return kvm.admin && kvm.multipleAccounts;
    if (['log', 'store', 'settings'].includes(view)) return kvm.admin;
    return VIEWS.includes(view);
  };
  const sections = VIEWS.map((name) => document.getElementById('view-' + name));
  const links = document.querySelectorAll('.nav-item[data-view]');
  const title = document.getElementById('view-title');
  const navigation = document.querySelector('.sidebar');
  const more = document.getElementById('nav-more');
  const overflow = document.getElementById('nav-overflow');
  const overflowList = overflow.querySelector('ul');
  const navigationItems = [...navigation.querySelectorAll(':scope > .nav-group > ul > li, :scope > ul > li')];
  const originalLists = navigationItems.map((item) => item.parentElement);
  const mobileNavigation = matchMedia('(max-width: 40rem)');
  const closeOverflow = () => overflow.hidePopover();
  const updateMore = () => {
    more.toggleAttribute('data-current', !!overflow.querySelector('[aria-current="page"]'));
  };
  const arrangeNavigation = () => {
    const slots = Math.max(3, Math.floor((navigation.clientWidth - 12) / 76));
    const permitted = navigationItems.filter((item) => !item.querySelector('[data-view]') || canView(item.querySelector('[data-view]').dataset.view));
    const visible = mobileNavigation.matches && slots < permitted.length ? slots - 1 : permitted.length;
    navigationItems.forEach((item, index) => {
      const position = permitted.indexOf(item);
      item.hidden = position < 0;
      const target = item.hidden || position < visible ? originalLists[index] : overflowList;
      target.append(item);
    });
    more.hidden = visible === permitted.length;
    if (more.hidden) closeOverflow();
    updateMore();
  };
  overflow.addEventListener('toggle', () => more.setAttribute('aria-expanded', String(overflow.matches(':popover-open'))));
  overflow.addEventListener('click', (event) => {
    if (event.target.closest('.nav-item')) closeOverflow();
  });
  document.addEventListener('kvm:view', () => { closeOverflow(); updateMore(); });
  new ResizeObserver(arrangeNavigation).observe(navigation);
  mobileNavigation.addEventListener('change', arrangeNavigation);
  arrangeNavigation();


  const showView = () => {
    const wanted = location.hash.slice(1).split('/')[0];
    const name = canView(wanted) ? wanted : 'home';
    sections.forEach((section) => { section.hidden = section.id !== 'view-' + name; });
    links.forEach((link) => {
      if (link.dataset.view === name) link.setAttribute('aria-current', 'page');
      else link.removeAttribute('aria-current');
    });
    title.textContent = document.getElementById('view-' + name).dataset.title;
    kvm.view = name;
    document.dispatchEvent(new CustomEvent('kvm:view', { detail: name }));
  };

  window.addEventListener('hashchange', showView);
  document.addEventListener('kvm:account-mode', () => {
    arrangeNavigation();
    if (!canView(kvm.view)) showView();
  });
  window.addEventListener('pageshow', async (event) => {
    if (!event.persisted || !kvm.signedIn()) return;
    const result = await kvm.api('/api/session', { background: true });
    if (!result?.ok || result.data.multipleAccounts === kvm.multipleAccounts) return;
    kvm.multipleAccounts = result.data.multipleAccounts === true;
    document.dispatchEvent(new Event('kvm:account-mode'));
  });

  const say = (text, ok) => {
    passwordMessage.textContent = text;
    passwordMessage.className = ok ? 'ok' : 'err';
  };

  passwordForm.addEventListener('submit', async (e) => {
    e.preventDefault();
    const current = document.getElementById('current-password').value;
    const next = document.getElementById('new-password').value;
    const confirm = document.getElementById('confirm-password').value;

    const r = await kvm.api('/api/password', {
      method: 'POST',
      body: new URLSearchParams({ current_password: current, new_password: next, confirm_password: confirm }),
    });
    if (!r) {
      say('Cannot reach the board.', false);
    } else if (r.ok) {
      passwordDialog.close();
      passwordSuccess.textContent = 'Password changed. Your other sessions were signed out.';
    } else if (r.status !== 401) {
      say(kvm.message(r.data, 'The password could not be changed.'), false);
    }
  });

  let contributorsLoaded = false;
  let contributorsLoading = false;
  const loadContributors = async () => {
    if (contributorsLoaded || contributorsLoading) return;
    contributorsLoading = true;
    const status = document.getElementById('contributors-status');
    status.textContent = 'Loading contributors…';
    try {
      const contributors = [];
      for (let page = 1; ; page++) {
        const response = await fetch(project.urls.api + '/contributors?per_page=100&page=' + page, {
          credentials: 'omit',
          headers: { Accept: 'application/vnd.github+json' },
          signal: AbortSignal.timeout(15000),
        });
        if (!response.ok) throw new Error('Contributors unavailable');
        const entries = response.status === 204 ? [] : await response.json();
        if (!Array.isArray(entries)) throw new Error('Invalid contributor list');
        contributors.push(...entries);
        if (entries.length < 100) break;
      }
      const list = document.getElementById('about-contributors');
      const content = document.createDocumentFragment();
      const seen = new Set([project.maintainer.username.toLowerCase()]);
      contributors.forEach((contributor) => {
        const username = contributor.login;
        if (typeof username !== 'string' || seen.has(username.toLowerCase())) return;
        seen.add(username.toLowerCase());
        const node = document.getElementById('tpl-contributor').content.cloneNode(true);
        node.querySelector('a').href = 'https://github.com/' + encodeURIComponent(username);
        node.querySelector('img').src = 'https://github.com/' + encodeURIComponent(username) + '.png?size=96';
        node.querySelector('.about-owner-details').textContent = '@' + username;
        content.append(node);
      });
      list.replaceChildren(content);
      status.textContent = '';
      contributorsLoaded = true;
    } catch (error) {
      status.textContent = 'Contributors could not be loaded. View the full list on GitHub.';
    } finally {
      contributorsLoading = false;
    }
  };
  document.addEventListener('kvm:view', (event) => {
    if (event.detail === 'about') loadContributors();
  });

  let releasesLoaded = false;
  let releasesLoading = false;
  const loadReleases = async () => {
    if (releasesLoaded || releasesLoading) return;
    releasesLoading = true;
    const status = document.getElementById('releases-status');
    status.textContent = 'Loading release notes…';
    try {
      const response = await fetch(project.urls.api + '/releases?per_page=10', {
        credentials: 'omit', headers: { Accept: 'application/vnd.github+json' }, signal: AbortSignal.timeout(15000),
      });
      if (!response.ok) throw new Error('Releases unavailable');
      const releases = await response.json();
      if (!Array.isArray(releases)) throw new Error('Invalid releases');
      const content = document.createDocumentFragment();
      releases.forEach((release) => {
        const node = document.getElementById('tpl-about-release').content.cloneNode(true);
        node.querySelector('h4').textContent = release.name || release.tag_name;
        const time = node.querySelector('time');
        if (release.published_at) {
          time.dateTime = release.published_at;
          time.textContent = new Date(release.published_at).toLocaleDateString();
        }
        node.querySelector('p').textContent = release.body || 'No release notes provided.';
        content.append(node);
      });
      document.getElementById('about-releases').replaceChildren(content);
      status.textContent = releases.length ? '' : 'No releases have been published yet.';
      releasesLoaded = true;
    } catch (error) {
      status.textContent = 'Release notes could not be loaded. View releases on GitHub.';
    } finally {
      releasesLoading = false;
    }
  };

  document.getElementById('copy-project-link').addEventListener('click', async () => {
    const url = project.urls.repository;
    const status = document.getElementById('project-share-status');
    let copied = false;
    try {
      if (navigator.clipboard?.writeText) {
        await navigator.clipboard.writeText(url);
        copied = true;
      }
    } catch (error) { }
    if (!copied) {
      const input = document.createElement('textarea');
      input.value = url;
      input.className = 'sr-only';
      document.body.append(input);
      input.select();
      try { copied = document.execCommand('copy'); } catch (error) { copied = false; }
      input.remove();
    }
    status.textContent = copied ? 'Project link copied.' : url;
  });

  const aboutTabs = [...document.querySelectorAll('.about-tabs [role="tab"]')];
  const selectAboutTab = (selected) => {
    if (selected.id === 'about-tab-changelog') loadReleases();
    aboutTabs.forEach((tab) => {
      const active = tab === selected;
      tab.setAttribute('aria-selected', String(active));
      tab.tabIndex = active ? 0 : -1;
      document.getElementById(tab.getAttribute('aria-controls')).hidden = !active;
    });
  };
  const navigateAboutTab = (tab) => {
    const slug = tab.id.replace('about-tab-', '');
    location.hash = slug === 'overview' ? 'about' : 'about/' + slug;
  };
  document.addEventListener('kvm:view', (event) => {
    if (event.detail !== 'about') return;
    const slug = location.hash.slice(1).split('/')[1] || 'overview';
    selectAboutTab(aboutTabs.find((tab) => tab.id === 'about-tab-' + slug) || aboutTabs[0]);
  });
  aboutTabs.forEach((tab, index) => {
    tab.addEventListener('click', () => navigateAboutTab(tab));
    tab.addEventListener('keydown', (event) => {
      let next;
      if (event.key === 'ArrowRight') next = (index + 1) % aboutTabs.length;
      else if (event.key === 'ArrowLeft') next = (index + aboutTabs.length - 1) % aboutTabs.length;
      else if (event.key === 'Home') next = 0;
      else if (event.key === 'End') next = aboutTabs.length - 1;
      else return;
      event.preventDefault();
      navigateAboutTab(aboutTabs[next]);
      aboutTabs[next].focus();
    });
  });

  document.getElementById('signout').addEventListener('click', async () => {
    const token = sessionStorage.getItem('kvm-token');
    try {
      await fetch('/api/logout', { method: 'POST', headers: { Authorization: 'Bearer ' + token } });
    } catch (err) {
      // the board's copy of the session expires on its own
    }
    kvm.toLogin();
  });
  showView();
  document.body.classList.remove('pending');
  kvm.finishStartup();
})();
