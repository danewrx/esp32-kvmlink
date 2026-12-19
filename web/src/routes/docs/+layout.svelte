<script lang="ts">
	import { page } from '$app/state';
	import { asset, resolve } from '$app/paths';
	import { DOCS, GROUPS } from '../../lib/docs-meta';

	let { children } = $props();
	const current = $derived(page.params.slug);
	const R = 'https://github.com/danewrx/esp32-kvmlink';
</script>

<a class="skip" href="#main">Skip to content</a>
<header class="top">
	<a class="brand" href={resolve('/docs')}><img src={asset('kvmlink-mark.svg')} alt="" width="24" height="24" />KVMLink <span>docs</span></a>
	<nav aria-label="Site">
		<a href={resolve('/')}>Website</a>
		<a href={R} target="_blank" rel="noopener noreferrer">GitHub</a>
	</nav>
</header>
<div class="shell">
	<nav class="side" aria-label="Documentation">
		<a class="all" class:cur={!current} href={resolve('/docs')}>Contents</a>
		{#each GROUPS as g (g)}
			<h2>{g}</h2>
			{#each DOCS.filter((d) => d.group === g) as d (d.slug)}
				<a class:cur={current === d.slug} href="{resolve('/docs')}/{d.slug}" aria-current={current === d.slug ? 'page' : undefined}>{d.title}</a>
			{/each}
		{/each}
	</nav>
	<main id="main">{@render children()}</main>
</div>

<style>
	:global(body:has(.shell)) { background: #0a0a0a; }
	.top { position: sticky; top: 0; z-index: 20; display: flex; align-items: center; justify-content: space-between; height: 52px; padding: 0 20px; background: #0a0a0a; border-bottom: 1px solid var(--line); }
	.brand { display: inline-flex; align-items: center; gap: 10px; font-weight: 650; text-decoration: none; }
	.brand span { color: var(--faint); font-weight: 400; }
	.top nav { display: flex; gap: 20px; font-size: 13.5px; }
	.top nav a { text-decoration: none; color: var(--muted); }
	.top nav a:hover { color: var(--ink); }
	.shell { display: grid; grid-template-columns: 250px minmax(0, 1fr); min-height: calc(100vh - 52px); }
	.side { position: sticky; top: 52px; align-self: start; height: calc(100vh - 52px); overflow-y: auto; padding: 20px 14px 40px; border-right: 1px solid var(--line); background: #0d0d0d; display: grid; align-content: start; gap: 1px; }
	.side h2 { font: 600 11.5px/1 var(--sans); letter-spacing: .08em; text-transform: uppercase; color: var(--faint); margin: 22px 0 6px 10px; }
	.side a { text-decoration: none; font-size: 13.5px; color: var(--muted); padding: 6px 10px; border-radius: 6px; }
	.side a:hover { color: var(--ink); background: rgb(255 255 255 / .05); }
	.side a.cur { color: var(--ink); background: rgb(255 255 255 / .08); box-shadow: inset 2px 0 var(--accent); }
	.all { font-weight: 600; }
	main { min-width: 0; padding: 36px clamp(20px, 4vw, 56px) 80px; }
	@media (max-width: 860px) {
		.shell { grid-template-columns: 1fr; }
		.side { position: static; height: auto; border-right: 0; border-bottom: 1px solid var(--line); }
	}
</style>
