// Publishes the installers from the repo root at the site root, so `curl -fsSL https://kvmlink.dane.gg/install | bash` works.
// The copies in static/ are generated (and git-ignored); the files at the repo root stay the single source.
import { copyFileSync } from 'node:fs';

copyFileSync(new URL('../../install.sh', import.meta.url), new URL('../static/install', import.meta.url));
copyFileSync(new URL('../../install.ps1', import.meta.url), new URL('../static/install.ps1', import.meta.url));
