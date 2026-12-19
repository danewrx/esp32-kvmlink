import { redirect } from '@sveltejs/kit';
import type { RequestHandler } from './$types';

// Boards ask for /catalog/index.json, never the bare directory. People who open /catalog/ in a browser land on the index.
export const prerender = false;

export const GET: RequestHandler = () => redirect(302, '/catalog/index.json');
