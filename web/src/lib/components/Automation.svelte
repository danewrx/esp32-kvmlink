<script lang="ts">
	import { reveal } from '../reveal';
	import MockRofi from './mock/MockRofi.svelte';
	import MockKeys from './mock/MockKeys.svelte';
	import MockTerminal from './mock/MockTerminal.svelte';
</script>

<article id="automation" class="band" use:reveal>
			<div class="head">
				<p class="eyebrow">Automation</p>
				<h2>Automate anything.<span class="soft">It's just HTTP.</span></h2>
				<p>
					Create a scoped API key in the dashboard, then call it from a Stream Deck, a launcher like rofi, Home
					Assistant or your own scripts. The board serves interactive API docs at /docs.
				</p>
			</div>
			<div class="cols">
				<MockRofi />
				<div class="stack">
					<MockTerminal />
					<MockKeys />
				</div>
			</div>
</article>

<style>
		.band { scroll-margin-top: 80px; background: var(--glass); backdrop-filter: blur(18px); border: 1px solid var(--line); border-radius: 16px; padding: clamp(24px, 5vw, 64px); }
	.head { max-width: 640px; }
	h2 { font-size: clamp(30px, 3.6vw, 44px); }
	.head p:not(.eyebrow) { color: var(--muted); margin-top: 20px; font-size: 17px; }
	.stack { display: grid; gap: 20px; min-width: 0; }
	.cols { display: grid; grid-template-columns: minmax(0, 2fr) minmax(0, 1fr); gap: 20px; align-items: stretch; margin-top: 48px; }
	@media (max-width: 860px) { .cols { grid-template-columns: 1fr; } }
</style>
