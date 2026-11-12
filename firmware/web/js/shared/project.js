(() => {
  window.projectReady = (async () => {
    const response = await fetch('/project.json', { signal: AbortSignal.timeout(15000) });
    if (!response.ok) throw new Error('Project manifest unavailable');
    const settings = await response.json();
    if (settings.schemaVersion !== 1) throw new Error('Unsupported project manifest');
    const repository = 'https://github.com/' + settings.github.owner + '/' + settings.github.repository;
    const profile = 'https://github.com/' + settings.maintainer.username;
    const text = Object.fromEntries(Object.entries(settings.text).map(([key, value]) => [key,
      value.replaceAll('{name}', settings.name).replaceAll('{shortName}', settings.shortName),
    ]));
    const project = {
      ...settings,
      text, // Product copy with name placeholders expanded.
      maintainer: { ...settings.maintainer, handle: '@' + settings.maintainer.username }, // Display handle in Contributors.
      urls: {
        ...settings.links, // Donation and Discord links defined above.
        repository, // GitHub option, Star button, Copy link action and QR code destination.
        maintainer: profile, // Featured maintainer’s clickable profile.
        maintainerAvatar: profile + '.png?size=160', // Featured maintainer’s GitHub profile picture.
        contributors: repository + '/graphs/contributors', // Fallback link below the contributor list.
        releases: repository + '/releases', // Fallback link in Changelog.
        issues: repository + '/issues', // Derived issue tracker URL; available for future support links.
        contributing: repository + '/blob/main/CONTRIBUTING.md', // Derived contribution guide URL; available for future links.
        api: 'https://api.github.com/repos/' + settings.github.owner + '/' + settings.github.repository, // Base URL for contributor and release requests.
      },
    };
    window.project = project;
    return project;
  })();
  // Each page reports loading failures through project-ui.js.
  window.projectReady.catch(() => {});
})();
