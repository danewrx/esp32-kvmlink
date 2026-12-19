<script lang="ts">
	import { reveal } from '../reveal';
	const R = 'https://github.com/danewrx/esp32-kvmlink';
	const cards = [
		['Add your KVM', 'Write a profile for another hotkey KVM and share it in the catalogue.', R + '/blob/main/catalog/README.md'],
		['Report an issue', 'Found a bug or have an idea? Open an issue on GitHub.', R + '/issues'],
		['Join the Discord', 'Ask questions and share your setup.', 'https://discord.gg/kdAFC7Frss']
	];
</script>

<section id="contribute" class="contribute">
	<div class="wrap">
		<div class="sec-head" use:reveal><h2>Help make it better.<span class="soft">Contributions welcome.</span></h2></div>
		<div class="grid" use:reveal>
			{#each cards as [t, d, h] (t)}
				<a class="card" href={h} target="_blank" rel="noopener noreferrer">
					<h3>{t} <span aria-hidden="true">→</span></h3>
					<p>{d}</p>
				</a>
			{/each}
		</div>
		<p class="support">
			If KVMLink is useful to you, you can support it on
			<a href="https://github.com/sponsors/danewrx" target="_blank" rel="noopener noreferrer">GitHub Sponsors</a> or
			<a href="https://ko-fi.com/danewrx" target="_blank" rel="noopener noreferrer">Ko-fi</a>.
		</p>
	</div>
</section>

<style>
	.contribute { padding-bottom: var(--section); }
	.grid { display: grid; grid-template-columns: repeat(3, 1fr); gap: 20px; }
	.card { display: block; background: var(--card); border: 1px solid var(--line); border-radius: 16px; padding: 28px; text-decoration: none; transition: border-color .2s; }
	.card:hover { border-color: var(--line-2); }
	h3 { font-size: 20px; }
	h3 span { display: inline-block; transition: transform .2s var(--ease); }
	.card:hover h3 span { transform: translateX(4px); }
	.card p { color: var(--muted); margin-top: 8px; }
	.support { text-align: center; color: var(--muted); font-size: 14.5px; margin-top: 32px; }
	.support a { color: var(--accent-ink); text-underline-offset: 3px; }
	@media (max-width: 860px) { .grid { grid-template-columns: 1fr; } }
</style>
