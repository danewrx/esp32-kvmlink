// The docs pages. Each one is rendered at build time from a markdown file in the repo (see lib/server/docs.ts),
// so the GitHub files stay the single source of truth. Add a page by adding an entry here and an import there.
export type DocMeta = { slug: string; title: string; path: string; blurb: string; group: string };

export const DOCS: DocMeta[] = [
	{ slug: 'overview', title: 'Overview', path: 'README.md', group: 'Getting started', blurb: 'What KVMLink is, how it works and which hardware it supports.' },
	{ slug: 'setup', title: 'Firmware and first setup', path: 'firmware/README.md', group: 'Getting started', blurb: 'Flash the board, connect it to Wi-Fi and fix common problems.' },
	{ slug: 'api', title: 'API guide', path: 'api/README.md', group: 'Using KVMLink', blurb: 'Run actions from scripts, launchers and a Stream Deck.' },
	{ slug: 'catalogue', title: 'KVM catalogue', path: 'catalog/README.md', group: 'Using KVMLink', blurb: 'Install, write and share profiles for more KVM models.' },
	{ slug: 'releases', title: 'Firmware updates', path: 'docs/firmware-releases.md', group: 'Project', blurb: 'Publish signed releases and set up over-the-air updates.' },
	{ slug: 'contributing', title: 'Contributing', path: 'CONTRIBUTING.md', group: 'Project', blurb: 'Branch names, commits, checks and how to work on the code.' }
];

export const GROUPS = [...new Set(DOCS.map((d) => d.group))];
