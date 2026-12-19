import { Marked, type Token, type Tokens } from 'marked';
import { resolve } from '$app/paths';
import { DOCS, type DocMeta } from '../docs-meta';
import readme from '../../../../README.md?raw';
import setup from '../../../../firmware/README.md?raw';
import api from '../../../../api/README.md?raw';
import catalogue from '../../../../catalog/README.md?raw';
import releases from '../../../../docs/firmware-releases.md?raw';
import contributing from '../../../../CONTRIBUTING.md?raw';

const REPO = 'https://github.com/danewrx/esp32-kvmlink';
const sources: Record<string, string> = { overview: readme, setup, api, catalogue, releases, contributing };

export type Heading = { depth: number; text: string; id: string };
export type Related = { text: string; href: string };
export type Doc = { meta: DocMeta; html: string; headings: Heading[]; related: Related[] };

// GitHub-style heading ids, so in-page links like #hardware-and-profiles keep working. Works on plain text, never on HTML.
const slugify = (s: string) => s.toLowerCase().replace(/[^\p{L}\p{N}\s-]/gu, '').trim().replace(/\s/g, '-');

// The text of inline tokens without any markup, for heading ids and the "On this page" list.
const plain = (tokens: Token[]): string =>
	tokens.map((t) => ('tokens' in t && t.tokens ? plain(t.tokens) : 'text' in t ? String(t.text) : '')).join('');

const escapeHtml = (s: string) => s.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;');

// Draws the simple left-to-right chains the docs use (`A["x"] -->|label| B["y"]`) as HTML, so no diagram library is needed.
// shortcut: only linear `flowchart LR` chains; anything else falls back to the source as code. Upgrade to mermaid if a docs diagram branches.
function flowchart(src: string): string | undefined {
	const lines = src.trim().split('\n').map((l) => l.trim());
	if (!/^flowchart\s+LR$/i.test(lines[0] ?? '')) return;
	const edge = /^(\w+)(?:\["([^"]+)"\])?\s*(-->|---)(?:\|([^|]+)\|)?\s*(\w+)(?:\["([^"]+)"\])?$/;
	const labels = new Map<string, string>();
	const next = new Map<string, { to: string; arrow: boolean; text?: string }>();
	for (const l of lines.slice(1).filter(Boolean)) {
		const m = edge.exec(l);
		if (!m) return;
		if (m[2]) labels.set(m[1], m[2]);
		if (m[6]) labels.set(m[5], m[6]);
		next.set(m[1], { to: m[5], arrow: m[3] === '-->', text: m[4] });
	}
	const targets = new Set([...next.values()].map((e) => e.to));
	const start = [...next.keys()].find((k) => !targets.has(k));
	if (!start) return;
	let out = '<div class="flow">';
	for (let id: string | undefined = start; id; id = next.get(id)?.to) {
		out += `<span class="node">${escapeHtml(labels.get(id) ?? id)}</span>`;
		const e = next.get(id);
		if (e) out += `<span class="link${e.arrow ? ' arrow' : ''}">${e.text ? `<i>${escapeHtml(e.text)}</i>` : ''}</span>`;
	}
	return out + '</div>';
}

// Links to other repo markdown files become docs pages; any other repo path points at GitHub.
function rewrite(href: string, from: string): string {
	// Only web and mail links pass through; anything else (javascript:, data: ...) is neutralised.
	if (/^[a-z][a-z0-9+.-]*:/i.test(href)) return /^(https?|mailto):/i.test(href) ? href : '#';
	if (/^(#|\/\/)/.test(href)) return href;
	const [pathPart, hash = ''] = href.split('#');
	const dir = from.split('/').slice(0, -1);
	const parts: string[] = [];
	for (const p of [...dir, ...pathPart.split('/')]) {
		if (p === '..') parts.pop();
		else if (p && p !== '.') parts.push(p);
	}
	const path = parts.join('/');
	const target = DOCS.find((d) => d.path === path);
	if (target) return `${resolve('/docs')}/${target.slug}${hash ? '#' + hash : ''}`;
	return `${REPO}/blob/main/${path}${hash ? '#' + hash : ''}`;
}

export function render(slug: string): Doc | undefined {
	const meta = DOCS.find((d) => d.slug === slug);
	if (!meta) return;
	let md = sources[slug];
	// The README opens with a centred logo block for GitHub; the site has its own header.
	md = md.replace(/^<div align="center">[\s\S]*?<\/div>\s*/, '');
	const h1 = md.match(/^# (.+)\n+/);
	const title = h1 ? h1[1] : meta.title;
	if (h1) md = md.slice(h1[0].length);

	const related: Related[] = [];
	const nav = md.match(/^((?:\[[^\]]+\]\([^)]+\)(?:\s+·\s+)?)+)\n+/);
	if (nav) {
		md = md.slice(nav[0].length);
		for (const [, text, href] of nav[1].matchAll(/\[([^\]]+)\]\(([^)]+)\)/g)) {
			const to = rewrite(href, meta.path);
			if (!to.startsWith('#') && to.startsWith('http')) related.push({ text, href: to });
		}
	}

	const headings: Heading[] = [];
	const marked = new Marked({
		gfm: true,
		walkTokens(t) {
			if (t.type === 'link' || t.type === 'image') t.href = rewrite(t.href, meta.path);
		},
		renderer: {
			heading({ tokens, depth }: Tokens.Heading) {
				const text = this.parser.parseInline(tokens);
				const label = plain(tokens);
				const id = slugify(label);
				if (depth === 2 || depth === 3) headings.push({ depth, text: label, id });
				return `<h${depth} id="${id}"><a class="anchor" href="#${id}" aria-label="Link to this section">#</a>${text}</h${depth}>`;
			},
			code({ text, lang }: Tokens.Code) {
				const diagram = lang === 'mermaid' ? flowchart(text) : undefined;
				return diagram ?? `<pre><code>${escapeHtml(text)}</code></pre>`;
			},
			// Raw HTML in the markdown is escaped, except a few bare tags with no attributes.
			html({ text }: Tokens.HTML | Tokens.Tag) {
				return /^<\/?(br|kbd|details|summary)\s*\/?>$/i.test(text) ? text : escapeHtml(text);
			}
		}
	});
	return { meta: { ...meta, title }, html: marked.parse(md) as string, headings, related };
}
