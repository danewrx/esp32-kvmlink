import { error } from '@sveltejs/kit';
import { CATALOG_SOURCE } from '../../../lib/site';
import type { RequestHandler } from './$types';

// The KVM catalogue (https://kvmlink.dane.gg/catalog/index.json) - boards download profiles from here
export const prerender = false;

const TTL = 5 * 60_000; // serve from cache this long before asking GitHub again
const MISSING_TTL = 60_000; // remember "not found" so random paths can't make us hammer GitHub
const MAX_ENTRIES = 500;
const MAX_BYTES = 2 * 1024 * 1024;
const TYPES: Record<string, string> = {
	json: 'application/json; charset=utf-8',
	png: 'image/png',
	jpg: 'image/jpeg',
	jpeg: 'image/jpeg',
	webp: 'image/webp'
};

type Entry = { body: ArrayBuffer | null; type: string; at: number };
const cache = new Map<string, Entry>();

// shortcut: per-process cache, so each server instance fetches on its own; add a shared cache if the site runs on many instances.
async function load(path: string, type: string): Promise<Entry> {
	const hit = cache.get(path);
	if (hit && Date.now() - hit.at < (hit.body ? TTL : MISSING_TTL)) return hit;
	try {
		const res = await fetch(CATALOG_SOURCE + path, { signal: AbortSignal.timeout(8000) });
		if (res.status === 404) return remember(path, { body: null, type, at: Date.now() });
		if (!res.ok) throw new Error(`upstream ${res.status}`);
		const body = await res.arrayBuffer();
		if (body.byteLength > MAX_BYTES) throw new Error('too large');
		return remember(path, { body, type, at: Date.now() });
	} catch (e) {
		// GitHub is unreachable or misbehaving: keep serving the last good copy instead of failing boards.
		if (hit?.body) return hit;
		throw e;
	}
}

function remember(path: string, entry: Entry): Entry {
	if (cache.size >= MAX_ENTRIES) cache.delete(cache.keys().next().value as string);
	cache.set(path, entry);
	return entry;
}

export const GET: RequestHandler = async ({ params }) => {
	const path = params.path;
	// Only catalogue-shaped paths: lowercase names, no "..", and a known file type.
	const ext = path.split('.').pop() ?? '';
	if (!/^[a-z0-9][a-z0-9/_.-]*$/.test(path) || path.includes('..') || path.includes('//') || !TYPES[ext]) error(404, 'Not found');
	if (path !== 'index.json' && !path.startsWith('brands/')) error(404, 'Not found');

	let entry: Entry;
	try {
		entry = await load(path, TYPES[ext]);
	} catch {
		error(502, 'The catalogue source is unavailable');
	}
	if (!entry.body) error(404, 'Not found');
	return new Response(entry.body, {
		headers: { 'Content-Type': entry.type, 'Cache-Control': 'public, max-age=300', 'X-Content-Type-Options': 'nosniff' }
	});
};
