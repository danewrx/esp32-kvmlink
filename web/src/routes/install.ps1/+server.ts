import script from '../../../../install.ps1?raw';
import type { RequestHandler } from './$types';

// `irm https://kvmlink.dane.gg/install.ps1 | iex`
export const prerender = false;

export const GET: RequestHandler = () => new Response(script, { headers: { 'Content-Type': 'text/plain; charset=utf-8' } });
