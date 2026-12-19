<script lang="ts">
	import { resolve } from '$app/paths';
	import { DOCS, GROUPS } from '../../lib/docs-meta';
</script>

<svelte:head><title>Documentation — KVMLink</title></svelte:head>

<article>
	<h1>KVMLink documentation</h1>
	<p class="lead">Guides for setting up KVMLink, using its API and contributing. The same pages live in the GitHub repository.</p>
	{#each GROUPS as g (g)}
		<h2>{g}</h2>
		<ul>
			{#each DOCS.filter((d) => d.group === g) as d (d.slug)}
				<li><a href="{resolve('/docs')}/{d.slug}">{d.title}</a><span> — {d.blurb}</span></li>
			{/each}
		</ul>
	{/each}
</article>

<style>
	article { max-width: 820px; }
	h1 { font-size: clamp(26px, 3.2vw, 34px); letter-spacing: -.03em; margin-bottom: 16px; padding-bottom: 14px; border-bottom: 1px solid var(--line-2); }
	.lead { font-size: 15px; margin-bottom: 8px; }
	h2 { font-size: 21px; letter-spacing: -.02em; margin: 36px 0 12px; padding-bottom: 8px; border-bottom: 1px solid var(--line); }
	ul { padding-left: 1.2em; list-style: disc; }
	li { margin: 8px 0; color: var(--muted); }
	li a { color: var(--accent-ink); text-underline-offset: 3px; }
	li span { color: var(--muted); }
</style>
