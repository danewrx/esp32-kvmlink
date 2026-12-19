<script lang="ts">
	import { asset, resolve } from '$app/paths';

	let scrolled = $state(false);
	let menu: HTMLDetailsElement | undefined = $state();
	const links = [
		['Features', `${resolve('/')}#features`],
		['Supported devices', `${resolve('/')}#hardware`],
		['Docs', resolve('/docs')],
		['FAQ', `${resolve('/')}#faq`],
		['Contribute', `${resolve('/')}#contribute`]
	];
</script>

<svelte:window onscroll={() => (scrolled = scrollY > 8)} />
<a class="skip" href="#main">Skip to content</a>
<header class:scrolled>
	<div class="wrap bar">
		<a class="brand" href={resolve('/')}><img src={asset('kvmlink-mark.svg')} alt="" width="28" height="28" />KVMLink</a>
		<nav class="nav" aria-label="Primary">
			{#each links as [l, h] (h)}<a href={h}>{l}</a>{/each}
		</nav>
		<div class="actions">
			<a class="gh" href="https://github.com/danewrx/esp32-kvmlink" target="_blank" rel="noopener noreferrer" aria-label="KVMLink on GitHub"><svg viewBox="0 0 24 24" fill="currentColor" aria-hidden="true"><path d="M12 .5a11.5 11.5 0 00-3.64 22.41c.58.1.79-.25.79-.56v-2c-3.2.7-3.88-1.37-3.88-1.37-.52-1.33-1.28-1.69-1.28-1.69-1.04-.71.08-.7.08-.7 1.15.08 1.76 1.18 1.76 1.18 1.03 1.76 2.69 1.25 3.35.96.1-.74.4-1.25.73-1.54-2.55-.29-5.24-1.28-5.24-5.69 0-1.26.45-2.28 1.18-3.09-.12-.29-.51-1.46.11-3.04 0 0 .97-.31 3.17 1.18a11 11 0 015.78 0c2.2-1.49 3.17-1.18 3.17-1.18.63 1.58.23 2.75.11 3.04.74.81 1.18 1.83 1.18 3.09 0 4.42-2.69 5.39-5.26 5.68.41.36.78 1.06.78 2.14v3.17c0 .31.21.67.8.56A11.5 11.5 0 0012 .5z"/></svg></a>
			<a class="btn btn-accent cta" href="{resolve('/')}#install"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M12 4v12m-5-5 5 5 5-5M5 20h14"/></svg>Install</a>
		</div>
		<details class="menu" bind:this={menu}>
			<summary aria-label="Menu"><span></span></summary>
			<nav aria-label="Mobile">
				{#each links as [l, h] (h)}<a href={h} onclick={() => (menu!.open = false)}>{l}</a>{/each}
			</nav>
		</details>
	</div>
</header>

<style>
	header { position: sticky; top: 0; z-index: 50; }
	.bar { position: relative; transform: translateY(20px); max-width: var(--max); display: grid; grid-template-columns: 1fr auto 1fr; align-items: center; gap: 16px; height: 64px; box-sizing: border-box; border: 1px solid transparent; border-radius: 16px; transition: max-width .45s var(--ease), transform .45s var(--ease), background .3s, border-color .3s, padding .45s var(--ease), box-shadow .3s; }
	header.scrolled .bar { max-width: 920px; transform: translateY(12px); padding-inline: 14px 10px; background: rgb(17 17 17 / .78); backdrop-filter: blur(18px); border-color: var(--line); box-shadow: 0 16px 40px -16px rgb(0 0 0 / .8); }
	.brand { justify-self: start; display: flex; align-items: center; gap: 10px; font-weight: 650; font-size: 17px; text-decoration: none; letter-spacing: -.01em; }
	.nav { display: flex; gap: 2px; }
	.nav a { text-decoration: none; font-size: 13.5px; color: var(--muted); padding: 7px 12px; border-radius: 9px; transition: color .15s, background .15s; }
	.nav a:hover { color: var(--ink); background: rgb(255 255 255 / .06); }
	.actions { justify-self: end; display: flex; align-items: center; gap: 16px; }
	.gh { display: grid; place-items: center; color: var(--muted); transition: color .15s; }
	.gh:hover { color: var(--ink); }
	.gh :global(svg) { width: 22px; height: 22px; }
	.cta { height: 34px; gap: 7px; padding: 0 14px; font-size: 13px; border-radius: 10px; box-shadow: none; }
	.cta:active { transform: none; box-shadow: none; }
	.cta :global(svg) { width: 16px; height: 16px; }
	.menu { display: none; }
	summary { list-style: none; cursor: pointer; width: 40px; height: 40px; display: grid; place-items: center; border-radius: 10px; }
	summary::-webkit-details-marker { display: none; }
	summary span, summary span::before { display: block; width: 18px; height: 2px; background: var(--ink); border-radius: 2px; position: relative; }
	summary span::before { content: ""; top: -6px; box-shadow: 0 12px var(--ink); }
	.menu nav { position: absolute; left: 0; right: 0; top: calc(100% + 8px); display: grid; background: #111; border: 1px solid var(--line); border-radius: 16px; box-shadow: 0 20px 40px -16px rgb(0 0 0 / .8); padding: 4px 16px 8px; }
	.menu nav a { padding: 12px 0; text-decoration: none; border-bottom: 1px solid var(--line); }
	.menu nav a:last-child { border-bottom: 0; }
	@media (max-width: 820px) {
		.bar { grid-template-columns: 1fr auto auto; }
		.nav { display: none; }
		.menu { display: block; }
	}
</style>
