<script lang="ts">
	import { reveal } from '../reveal';
	const R = 'https://github.com/danewrx/esp32-kvmlink';
	// Icon path data (24x24). Outlines are stroked; the Discord logo (Simple Icons, CC0) is filled.
	const cards: [string, string, string, string, boolean?][] = [
		['Add your KVM', 'Write a profile for another hotkey KVM and share it in the catalogue.', R + '/blob/main/catalog/README.md', 'M3 6h18v12H3zM8 10v4M6 12h4M15 11h3M15 14h3'],
		['Report an issue', 'Found a bug or have an idea? Open an issue on GitHub.', R + '/issues', 'M12 3a9 9 0 1 0 0 18 9 9 0 0 0 0-18ZM12 8v5M12 16h.01'],
		['Join the Discord', 'Ask questions and share your setup.', 'https://discord.gg/kdAFC7Frss', 'M20.317 4.3698a19.7913 19.7913 0 00-4.8851-1.5152.0741.0741 0 00-.0785.0371c-.211.3753-.4447.8648-.6083 1.2495-1.8447-.2762-3.68-.2762-5.4868 0-.1636-.3933-.4058-.8742-.6177-1.2495a.077.077 0 00-.0785-.037 19.7363 19.7363 0 00-4.8852 1.515.0699.0699 0 00-.0321.0277C.5334 9.0458-.319 13.5799.0992 18.0578a.0824.0824 0 00.0312.0561c2.0528 1.5076 4.0413 2.4228 5.9929 3.0294a.0777.0777 0 00.0842-.0276c.4616-.6304.8731-1.2952 1.226-1.9942a.076.076 0 00-.0416-.1057c-.6528-.2476-1.2743-.5495-1.8722-.8923a.077.077 0 01-.0076-.1277c.1258-.0943.2517-.1923.3718-.2914a.0743.0743 0 01.0776-.0105c3.9278 1.7933 8.18 1.7933 12.0614 0a.0739.0739 0 01.0785.0095c.1202.099.246.1981.3728.2924a.077.077 0 01-.0066.1276 12.2986 12.2986 0 01-1.873.8914.0766.0766 0 00-.0407.1067c.3604.698.7719 1.3628 1.225 1.9932a.076.076 0 00.0842.0286c1.961-.6067 3.9495-1.5219 6.0023-3.0294a.077.077 0 00.0313-.0552c.5004-5.177-.8382-9.6739-3.5485-13.6604a.061.061 0 00-.0312-.0286zM8.02 15.3312c-1.1825 0-2.1569-1.0857-2.1569-2.419 0-1.3332.9555-2.4189 2.157-2.4189 1.2108 0 2.1757 1.0952 2.1568 2.419 0 1.3332-.9555 2.4189-2.1569 2.4189zm7.9748 0c-1.1825 0-2.1569-1.0857-2.1569-2.419 0-1.3332.9554-2.4189 2.1569-2.4189 1.2108 0 2.1757 1.0952 2.1568 2.419 0 1.3332-.946 2.4189-2.1568 2.4189Z', true]
	];
</script>

<section id="contribute" class="contribute">
	<div class="wrap sc">
		<div class="sec-head" use:reveal><h2>Help make it better.<span class="soft">Contributions welcome.</span></h2></div>
		<div class="grid" use:reveal>
			{#each cards as [t, d, h, icon, filled] (t)}
				<a class="card" href={h} target="_blank" rel="noopener noreferrer">
					<span class="ic"><svg viewBox="0 0 24 24" fill={filled ? 'currentColor' : 'none'} stroke={filled ? 'none' : 'currentColor'} stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d={icon} /></svg></span>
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
	.card { display: block; background: rgb(255 255 255 / .03); border: 1px solid var(--line); border-radius: 16px; padding: 28px; text-decoration: none; transition: border-color .2s; }
	.card:hover { border-color: var(--line-2); }
	.ic { display: grid; place-items: center; width: 40px; height: 40px; margin-bottom: 16px; border: 1px solid var(--line); border-radius: 12px; background: var(--card-2); color: var(--accent); }
	.ic svg { width: 20px; height: 20px; }
	h3 { font-size: 20px; }
	h3 span { display: inline-block; transition: transform .2s var(--ease); }
	.card:hover h3 span { transform: translateX(4px); }
	.card p { color: var(--muted); margin-top: 8px; }
	.support { text-align: center; color: var(--muted); font-size: 14.5px; margin-top: 32px; }
	.support a { color: var(--accent-ink); text-underline-offset: 3px; }
	@media (max-width: 860px) { .grid { grid-template-columns: 1fr; } }
</style>
