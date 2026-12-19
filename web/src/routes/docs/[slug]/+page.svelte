<script lang="ts">
	import { resolve } from '$app/paths';
	import { DOCS } from '../../../lib/docs-meta';
	let { data } = $props();
	const doc = $derived(data.doc);
	const idx = $derived(DOCS.findIndex((d) => d.slug === doc.meta.slug));
	const prev = $derived(DOCS[idx - 1]);
	const next = $derived(DOCS[idx + 1]);
</script>

<svelte:head><title>{doc.meta.title} — KVMLink docs</title></svelte:head>

<div class="page">
	<article>
		<p class="crumbs"><a href={resolve('/docs')}>Docs</a> › {doc.meta.group}</p>
		<h1>{doc.meta.title}</h1>
		<div class="prose">{@html doc.html}</div>
		<div class="pager">
			{#if prev}<a class="prev" href="{resolve('/docs')}/{prev.slug}"><small>Previous</small>{prev.title}</a>{:else}<span></span>{/if}
			{#if next}<a class="next" href="{resolve('/docs')}/{next.slug}"><small>Next</small>{next.title}</a>{/if}
		</div>
	</article>
	{#if doc.headings.length > 1 || doc.related.length}
		<aside class="toc" aria-label="On this page">
			{#if doc.headings.length > 1}
				<h2>On this page</h2>
				{#each doc.headings as h (h.id)}<a class:sub={h.depth === 3} href="#{h.id}">{h.text}</a>{/each}
			{/if}
			{#if doc.related.length}
				<h2 class="rel">Related files</h2>
				{#each doc.related as r (r.href)}<a class="ext" href={r.href} target="_blank" rel="noopener noreferrer">{r.text} ↗</a>{/each}
			{/if}
		</aside>
	{/if}
</div>

<style>
	.page { display: grid; grid-template-columns: minmax(0, 1fr) 200px; gap: 48px; align-items: start; }
	article { min-width: 0; max-width: 820px; }
	.crumbs { font-size: 12.5px; color: var(--faint); margin-bottom: 10px; }
	.crumbs a { color: var(--muted); text-decoration: none; }
	.crumbs a:hover { color: var(--ink); }
	h1 { font-size: clamp(26px, 3.2vw, 34px); letter-spacing: -.03em; margin-bottom: 24px; padding-bottom: 14px; border-bottom: 1px solid var(--line-2); }
	.toc { position: sticky; top: 76px; display: grid; gap: 2px; font-size: 13px; }
	.toc h2 { font: 600 12px/1 var(--sans); letter-spacing: .08em; text-transform: uppercase; color: var(--faint); margin-bottom: 10px; }
	.toc h2.rel { margin-top: 22px; }
	.toc a { text-decoration: none; color: var(--muted); padding: 4px 0 4px 12px; border-left: 1px solid var(--line); }
	.toc a:hover { color: var(--ink); border-left-color: var(--accent); }
	.toc a.sub { padding-left: 24px; }
	.pager { display: flex; justify-content: space-between; gap: 16px; margin-top: 64px; padding-top: 24px; border-top: 1px solid var(--line); }
	.pager a { display: grid; gap: 4px; text-decoration: none; padding: 14px 18px; border: 1px solid var(--line); border-radius: 8px; background: #0d0d0d; min-width: 180px; }
	.pager a:hover { border-color: var(--line-2); }
	.pager small { color: var(--faint); font-size: 12px; }
	.next { text-align: right; margin-left: auto; }
	@media (max-width: 1100px) { .page { grid-template-columns: minmax(0, 1fr); } .toc { display: none; } }

	/* Markdown output. The HTML comes from {@html}, so these selectors have to be global. */
	.prose :global(h2) { font-size: 21px; letter-spacing: -.02em; margin: 40px 0 16px; padding-bottom: 8px; border-bottom: 1px solid var(--line); scroll-margin-top: 70px; }
	.prose :global(h3) { font-size: 18px; margin: 32px 0 12px; scroll-margin-top: 70px; }
	.prose :global(h4) { font-size: 15px; margin: 24px 0 8px; }
	.prose :global(.anchor) { position: absolute; margin-left: -1.2em; color: var(--faint); text-decoration: none; opacity: 0; }
	.prose :global(h2:hover .anchor), .prose :global(h3:hover .anchor) { opacity: 1; }
	.prose :global(h2), .prose :global(h3) { position: relative; }
	.prose :global(p), .prose :global(ul), .prose :global(ol) { margin: 0 0 16px; color: var(--ink-2); }
	.prose :global(ul), .prose :global(ol) { padding-left: 1.4em; list-style: revert; }
	.prose :global(li) { margin: 6px 0; }
	.prose :global(li > p) { margin: 0 0 8px; }
	.prose :global(a) { color: var(--accent-ink); text-underline-offset: 3px; }
	.prose :global(strong) { color: var(--ink); font-weight: 600; }
	.prose :global(code) { font: 13px var(--mono); background: var(--card-2); border: 1px solid var(--line); border-radius: 6px; padding: 1px 6px; }
	.prose :global(pre) { margin: 0 0 20px; padding: 14px 16px; background: #0d0d0d; border: 1px solid var(--line); border-radius: 8px; overflow-x: auto; font: 13px/1.65 var(--mono); }
	.prose :global(pre code) { background: none; border: 0; padding: 0; font: inherit; }
	.prose :global(.flow) { display: flex; align-items: center; flex-wrap: wrap; gap: 6px 0; margin: 0 0 24px; padding: 20px; background: #0d0d0d; border: 1px solid var(--line); border-radius: 8px; }
	.prose :global(.node) { padding: 10px 14px; border: 1px solid var(--line-2); border-radius: 8px; background: var(--card-2); font-size: 13px; text-align: center; }
	.prose :global(.link) { position: relative; flex: 1 1 70px; min-width: 70px; height: 1px; margin: 0 4px; background: var(--line-2); }
	.prose :global(.link.arrow::after) { content: ''; position: absolute; right: 0; top: -4px; border: 4px solid transparent; border-left: 7px solid var(--line-2); border-right: 0; }
	.prose :global(.link i) { position: absolute; left: 50%; bottom: 8px; translate: -50%; font-style: normal; font-size: 11.5px; color: var(--muted); white-space: nowrap; }
	.prose :global(blockquote) { margin: 0 0 16px; padding: 4px 18px; border-left: 2px solid var(--accent); color: var(--muted); }
	.prose :global(table) { width: 100%; border-collapse: collapse; margin: 0 0 20px; font-size: 14px; display: block; overflow-x: auto; }
	.prose :global(th), .prose :global(td) { text-align: left; padding: 10px 14px; border-bottom: 1px solid var(--line); vertical-align: top; }
	.prose :global(th) { color: var(--muted); font-weight: 600; background: rgb(255 255 255 / .03); }
	.prose :global(hr) { border: 0; border-top: 1px solid var(--line); margin: 32px 0; }
	.prose :global(img) { border-radius: 10px; }
	.prose :global(details) { margin: 0 0 16px; border: 1px solid var(--line); border-radius: 8px; padding: 12px 16px; }
	.prose :global(summary) { cursor: pointer; font-weight: 600; }
</style>
