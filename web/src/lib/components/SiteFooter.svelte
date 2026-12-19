<script lang="ts">
	import { asset, resolve } from '$app/paths';
	const R = 'https://github.com/danewrx/esp32-kvmlink';
	const cols = [
		['Project', [['Docs', resolve('/docs')], ['GitHub', R], ['Releases', R + '/releases'], ['API guide', resolve('/docs') + '/api']]],
		['Community', [['Discord', 'https://discord.gg/kdAFC7Frss'], ['Contributing', R + '/blob/main/CONTRIBUTING.md'], ['Report an issue', R + '/issues']]],
		['Support', [['GitHub Sponsors', 'https://github.com/sponsors/danewrx'], ['Ko-fi', 'https://ko-fi.com/danewrx']]]
	] as const;
</script>

<footer>
	<div class="wrap">
		<div class="grid">
			<div>
				<a class="brand" href={resolve('/')}><img src={asset('kvmlink-mark.svg')} alt="" width="28" height="28" />KVMLink</a>
				<p>An API for offline KVMs</p>
				<p class="by">Made by</p>
				<a class="author" href="https://x.com/danewrx" target="_blank" rel="noopener noreferrer">
					<img src={asset('avatar.jpg')} alt="" width="40" height="40" />
					<span><strong>Dane Buchanan</strong><small>@danewrx</small></span>
				</a>
			</div>
			{#each cols as [title, links] (title)}
				<nav aria-label={title}>
					<h3>{title}</h3>
					{#each links as [l, h] (h)}<a href={h} target={h.startsWith('http') ? '_blank' : undefined} rel={h.startsWith('http') ? 'noopener noreferrer' : undefined}>{l}</a>{/each}
				</nav>
			{/each}
		</div>
		<p class="legal">Copyright © 2026 Dane Buchanan</p>
	</div>
</footer>

<style>
	footer { background: var(--paper); border-top: 1px solid var(--line); padding: 56px 0 32px; }
	.grid { display: grid; grid-template-columns: 1.4fr repeat(3, 1fr); gap: 32px; }
	.brand { display: inline-flex; align-items: center; gap: 10px; font-weight: 650; font-size: 17px; text-decoration: none; }
	.grid p { color: var(--muted); margin-top: 12px; font-size: 14.5px; }
	.author { display: inline-flex; align-items: center; gap: 12px; margin-top: 8px; text-decoration: none; color: var(--ink); }
	.grid .by { margin-top: 24px; font-size: 13.5px; }
	.author img { border-radius: 50%; object-fit: cover; }
	.author span { display: grid; line-height: 1.35; }
	.author strong { font-size: 15px; font-weight: 600; }
	.author small { font-size: 13.5px; color: var(--muted); }
	.author:hover strong { color: var(--accent-ink); }
	h3 { font-size: 13px; font-weight: 600; letter-spacing: .06em; text-transform: uppercase; color: var(--faint); margin-bottom: 14px; }
	nav a { display: block; text-decoration: none; color: var(--ink-2); font-size: 15px; padding: 5px 0; }
	nav a:hover { color: var(--accent-ink); }
	.legal { margin-top: 48px; padding-top: 24px; border-top: 1px solid var(--line); color: var(--muted); font-size: 14px; }
	@media (max-width: 760px) { .grid { grid-template-columns: 1fr 1fr; } .grid > :first-child { grid-column: 1 / -1; } }
</style>
