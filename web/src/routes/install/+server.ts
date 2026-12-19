import script from '../../../../install.sh?raw';
import type { RequestHandler } from './$types';

// `curl -fsSL https://kvmlink.dane.gg/install | bash`. Served from the file at the repo root, so there is one copy of the script.
export const prerender = false;

export const GET: RequestHandler = () => new Response(script, { headers: { 'Content-Type': 'text/plain; charset=utf-8' } });
